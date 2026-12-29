#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include "FirmwareHost.h"

// The FM-1's button ids (fm1.h)
enum { BTN_OCT_DOWN = 0, BTN_OCT_UP = 1, BTN_SCL = 3, BTN_PLAY = 12, BTN_REC = 13 };
enum { ENC_SELECT = 0, ENC_ALGORITHM = 1, ENC_K1 = 2, ENC_PRESETS = 6 };

class LowreyProcessor : public juce::AudioProcessor
{
public:
    LowreyProcessor();
    ~LowreyProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Lowrey FM"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- for the window (message thread) ----
    FirmwareHost fw;
    juce::MidiKeyboardState keyboardState;
    std::atomic<uint32_t> heldButtons { 0 };          // the FM-1 buttons held from the window
    std::atomic<uint32_t> tappedButtons { 0 };        // (and each press, held for one block at least: a quick click counts)
    void pressButton (int bit)   { heldButtons.fetch_or (1u << bit); tappedButtons.fetch_or (1u << bit); }
    void releaseButton (int bit) { heldButtons.fetch_and (~(1u << bit)); }
    std::atomic<int> encoder[7] {};                    // clicks waiting for each encoder
    std::atomic<bool> followTempo { true };
    void requestMode (int m)          { pendingMode.store (m); }
    void requestClick (int x, int y)  { pendingClick.store ((x << 16) | (y & 0xFFFF)); }
    // (1.4) the window's changes, done between audio blocks (from the window's thread only)
    enum CmdKind { cmdParam, cmdTab, cmdBoost, cmdTempo, cmdBeat, cmdHome };
    void command (int kind, int a = 0, float v = 0.0f)
    {
        const uint32_t w = cmdW.load (std::memory_order_relaxed);
        if (w - cmdR.load (std::memory_order_acquire) >= (uint32_t) cmdQ.size()) return;   // (full: dropped)
        cmdQ[w % cmdQ.size()] = { kind, a, v };
        cmdW.store (w + 1, std::memory_order_release);
    }
    std::atomic<float> peak[2] {};                     // the output's level, for the meter (the window lets it fall)

private:
    void pull();                                       // one firmware block into the FIFO
    juce::CriticalSection fwLock;                      // the firmware is used by one thread at a time
    std::atomic<int> pendingMode { -1 }, pendingClick { -1 };
    double hostRate = 44100.0;
    std::vector<float> fifoL, fifoR;
    int fifoRead = 0, fifoWrite = 0;
    juce::LagrangeInterpolator interp[2];
    int64_t blocksRun = 0;
    bool leftSplash = false;
    struct Cmd { int kind, a; float v; };
    std::array<Cmd, 256> cmdQ {};
    std::atomic<uint32_t> cmdW { 0 }, cmdR { 0 };
    int16_t noteMap[16][128];                         // (OCT: each note from the DAW, where it went - its note off goes there too)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowreyProcessor)
};
