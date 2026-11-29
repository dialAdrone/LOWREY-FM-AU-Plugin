#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace lfm
{
    // Lowrey FM's colours, from the firmware's screen
    const juce::Colour ground { 0xff24160c }, panel { 0xff402818 }, rule { 0xff5a3a22 }, gold { 0xfff8a400 },
                       ink { 0xfff8fcd8 }, muted { 0xffc8bca0 }, navy { 0xff103870 }, body { 0xff1d1d20 };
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

// An endless knob: drag up/down or scroll; each step is one click of the encoder
class Knob : public juce::Component
{
public:
    std::function<void (int)> onTurn;
    std::function<juce::String()> label;
    bool big = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { lastY = e.position.y; acc = 0; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void step (int d) { angle += (float) d * 0.26f; if (onTurn) onTurn (d); repaint(); }
    float lastY = 0, acc = 0, angle = 0;
};

// A button that is held while the mouse is down (an FM-1 button), lit from the firmware
class FmButton : public juce::Component
{
public:
    FmButton (LowreyProcessor& p, int b, juce::String t) : proc (p), bit (b), text (std::move (t)) {}
    std::function<void()> onClick;        // instead of an FM-1 button
    int level = 0; bool red = false;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    LowreyProcessor& proc; int bit; juce::String text; bool down = false;
};

class LowreyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LowreyEditor (LowreyProcessor&);
    ~LowreyEditor() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    LowreyProcessor& proc;
    ScreenView screen;
    Knob modeKnob, algoKnob, presetKnob, k[4];
    FmButton octDown, octUp, hold, play, rec, lineUp, lineDown;
    juce::ToggleButton follow { "Follow Logic's tempo" };
    juce::MidiKeyboardComponent keyboard;
    juce::String tempoText, errorText;
    int shownMode = -2;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowreyEditor)
};
