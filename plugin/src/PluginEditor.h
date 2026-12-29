#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace lfm
{
    // Lowrey FM's colours (the installer's and the firmware's screen)
    const juce::Colour ground { 0xff24160c }, panel { 0xff402818 }, rule { 0xff5a3a22 }, gold { 0xfff8a400 },
                       ink { 0xfff8fcd8 }, muted { 0xffc8bca0 }, monitor { 0xff101828 }, bezel { 0xff0b0b0c },
                       btn { 0xff3a3a40 }, dim { 0xff5a4a3a };

    // text in the firmware's own 5x7 letters, each dot `scale` pixels
    void pixText (juce::Graphics&, const juce::String&, float x, float y, float scale, juce::Colour);
    float pixWidth (const juce::String&, float scale);
    void pixTextCentred (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float scale, juce::Colour);
}

// The FM-1's screen: clicking a card is pressing its button
class ScreenView : public juce::Component
{
public:
    explicit ScreenView (LowreyProcessor& p) : proc (p), image (juce::Image::RGB, 240, 240, true) {}
    void refresh();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    LowreyProcessor& proc;
    juce::Image image;
    int heldBit = -1;
};

// A knob after the fluted black knobs with a brushed silver cap: drag up/down or scroll.
// Endless (each step one click of an FM-1 encoder) or, with `value`, set from 0 to 1.
class Knob : public juce::Component
{
public:
    std::function<void (int)> onTurn;                 // endless: the clicks
    std::function<float()> value;                     // set: where it is (0..1)
    std::function<void (float)> onSet;                // set: moved to
    std::function<juce::String()> label;
    bool big = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void step (int d);
    float lastY = 0, acc = 0, angle = 0, startV = 0;
};

// A pixel button: pressed / released, lit when on
class PixButton : public juce::Component
{
public:
    std::function<void()> onPress, onRelease;
    std::function<juce::String()> text;
    bool lit = false, enabled = true;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    bool down = false;
};

// The FX monitor (its tabs: REV ECHO TAPE WARM VIB CRUSH ENV) or the ARP's: drag a row to change it
class Monitor : public juce::Component
{
public:
    Monitor (LowreyProcessor& p, bool arp) : proc (p), isArp (arp) {}
    int tab = 0;                                      // the FX monitor's tab picked
    int shownTab() const { return isArp ? arpTab : tab; }
    int arpTab = 7;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    std::function<void()> changed;
private:
    juce::Rectangle<float> rowArea (int r) const;
    juce::Rectangle<float> tabArea (int t) const;
    juce::Rectangle<float> onArea() const;
    LowreyProcessor& proc;
    bool isArp;
    int dragParam = -1; float dragStart = 0; juce::Point<float> downAt; bool moved = false;
};

// The output's level
class Meter : public juce::Component
{
public:
    float level[2] {};
    void paint (juce::Graphics&) override;
};

// A pixel tick box
class PixCheck : public juce::Component
{
public:
    std::function<bool()> state;
    std::function<void()> onClick;
    juce::String text;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); repaint(); }
};

// Everything, drawn at 1200 x 760 and scaled to the window
class Panel : public juce::Component
{
public:
    explicit Panel (LowreyProcessor&);
    void paint (juce::Graphics&) override;
    void tick();
    static constexpr int W = 1200, H = 760;
private:
    LowreyProcessor& proc;
    ScreenView screen;
    Monitor fx, arp;
    Meter meter;
    Knob modeKnob, tempoKnob, melloKnob, k[4];
    PixButton octDown, octUp, hold, fxBtn, arpBtn, play, tap, ctxA, ctxB, ctxC;
    PixCheck follow;
    juce::MidiKeyboardComponent keyboard;
    juce::String tempoText, ctxText, errorText;
    int lastMain = 0, shownCtx = -1;
    std::vector<double> taps;
    bool isBank (int mode) const;
    void stepMode (int d);
    void fwButton (PixButton&, int bit);
};

class LowreyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LowreyEditor (LowreyProcessor&);
    ~LowreyEditor() override { stopTimer(); }
    void paint (juce::Graphics& g) override { g.fillAll (lfm::ground); }
    void resized() override;
private:
    void timerCallback() override { panel.tick(); }
    Panel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowreyEditor)
};
