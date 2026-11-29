#include "PluginProcessor.h"
#include "PluginEditor.h"

static constexpr double FW_RATE = 44100.0;   // the firmware's own sample rate
static constexpr int FW_BLOCK = 256;

LowreyProcessor::LowreyProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    fifoL.assign (16384, 0.0f);
    fifoR.assign (16384, 0.0f);
    if (fw.load())
    {
        fw.setup();
        fw.master (1023);                     // full: Logic's fader does the rest
    }
}

bool LowreyProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void LowreyProcessor::prepareToPlay (double sampleRate, int)
{
    const juce::ScopedLock sl (fwLock);
    hostRate = sampleRate > 0 ? sampleRate : 44100.0;
    fifoRead = fifoWrite = 0;
    for (auto& i : interp) i.reset();
}

void LowreyProcessor::pull()
{
    if (fifoWrite + FW_BLOCK > (int) fifoL.size())        // make room: move what's left to the front
    {
        const int n = fifoWrite - fifoRead;
        std::memmove (fifoL.data(), fifoL.data() + fifoRead, sizeof (float) * (size_t) n);
        std::memmove (fifoR.data(), fifoR.data() + fifoRead, sizeof (float) * (size_t) n);
        fifoRead = 0; fifoWrite = n;
    }
    const float* b = fw.block();
    for (int i = 0; i < FW_BLOCK; ++i) { fifoL[(size_t) (fifoWrite + i)] = b[2 * i]; fifoR[(size_t) (fifoWrite + i)] = b[2 * i + 1]; }
    fifoWrite += FW_BLOCK;
    ++blocksRun;
}

void LowreyProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);   // the window's keyboard joins Logic's MIDI

    const juce::ScopedTryLock sl (fwLock);
    if (! sl.isLocked() || ! fw.ok()) return;

    // the window: modes, clicks, buttons, knobs
    const int m = pendingMode.exchange (-1);
    if (m >= 0) { fw.setMode (m); leftSplash = true; }
    const int c = pendingClick.exchange (-1);
    if (c >= 0) fw.click (c >> 16, c & 0xFFFF);
    fw.keys (0u, heldButtons.load());
    for (int e = 0; e < 7; ++e)
        if (const int d = encoder[e].exchange (0)) fw.turn (e, d);

    // Logic's MIDI (the notes, any channel, as the FM-1's MIDI in)
    for (const auto meta : midi)
    {
        const auto* d = meta.data;
        if (meta.numBytes >= 1 && d[0] < 0xF0)
            fw.midi (d[0], meta.numBytes > 1 ? d[1] : 0, meta.numBytes > 2 ? d[2] : 0);
    }

    // Logic's tempo
    if (followTempo.load())
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    fw.tempo (*bpm);

    // after the start screen (3 s), straight to bank A
    if (! leftSplash && blocksRun > (int64_t) (3.0 * FW_RATE / FW_BLOCK))
    {
        leftSplash = true;
        if (fw.getMode() < 0) fw.setMode (0);
    }

    // the firmware runs at 44.1 kHz; at other rates its sound is converted
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const double ratio = FW_RATE / hostRate;
    if (std::abs (ratio - 1.0) < 1.0e-9)
    {
        while (fifoWrite - fifoRead < n) pull();
        std::memcpy (outL, fifoL.data() + fifoRead, sizeof (float) * (size_t) n);
        if (outR) std::memcpy (outR, fifoR.data() + fifoRead, sizeof (float) * (size_t) n);
        fifoRead += n;
    }
    else
    {
        const int need = (int) std::ceil (n * ratio) + 8;
        while (fifoWrite - fifoRead < need) pull();
        const int used = interp[0].process (ratio, fifoL.data() + fifoRead, outL, n);
        if (outR) interp[1].process (ratio, fifoR.data() + fifoRead, outR, n);
        fifoRead += used;
    }
}

// ---- the settings, kept by Logic with the project and in its presets ----
void LowreyProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (! fw.ok()) return;
    juce::MemoryOutputStream out (dest, false);
    out.writeInt (0x4C464D50);                // "LFMP"
    out.writeInt (1);
    out.writeBool (followTempo.load());
    juce::HeapBlock<char> st ((size_t) fw.stateSize());
    int len;
    { const juce::ScopedLock sl (fwLock); len = fw.getState (st.get(), fw.stateSize()); }
    out.writeInt (len);
    out.write (st.get(), (size_t) len);
}

void LowreyProcessor::setStateInformation (const void* data, int size)
{
    if (! fw.ok()) return;
    juce::MemoryInputStream in (data, (size_t) size, false);
    if (in.readInt() != 0x4C464D50) return;
    in.readInt();                             // version
    followTempo.store (in.readBool());
    const int len = in.readInt();
    if (len <= 0 || len > 4096) return;
    juce::HeapBlock<char> st ((size_t) len);
    if (in.read (st.get(), len) != len) return;
    const juce::ScopedLock sl (fwLock);
    fw.setState (st.get(), len);
    leftSplash = true;
}

juce::AudioProcessorEditor* LowreyProcessor::createEditor() { return new LowreyEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LowreyProcessor(); }
