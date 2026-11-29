#include "PluginEditor.h"

static juce::Font pixelFont (float size, bool bold = true)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, bold ? juce::Font::bold : juce::Font::plain));
}

// ---------------- the screen ----------------
void ScreenView::refresh()
{
    if (! proc.fw.ok()) return;
    const uint16_t* fb = proc.fw.screen();
    juce::Image::BitmapData bd (image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 240; ++x)
        {
            const uint16_t q = fb[y * 240 + x];
            bd.setPixelColour (x, y, juce::Colour ((juce::uint8) ((q >> 11) << 3 | (q >> 13)),
                                                   (juce::uint8) (((q >> 5) & 63) << 2 | ((q >> 9) & 3)),
                                                   (juce::uint8) ((q & 31) << 3 | ((q >> 2) & 7))));
        }
    repaint();
}

void ScreenView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);   // crisp pixels
    g.drawImage (image, getLocalBounds().toFloat());
}

void ScreenView::mouseDown (const juce::MouseEvent& e)
{
    if (! proc.fw.ok()) return;
    const int x = (int) (e.position.x * 240.0f / (float) getWidth()), y = (int) (e.position.y * 240.0f / (float) getHeight());
    if (proc.fw.getMode() < 0) { proc.requestMode (0); return; }     // the start screen: on to bank A
    const int b = proc.fw.cardButton (x, y);
    if (b >= 0) { heldBit = b; proc.heldButtons.fetch_or (1u << b); }   // a card: its button, held while the mouse is down
    else proc.requestClick (x, y);                                      // the drum sequencer, the sequencer
}

void ScreenView::mouseUp (const juce::MouseEvent&)
{
    if (heldBit >= 0) { proc.heldButtons.fetch_and (~(1u << heldBit)); heldBit = -1; }
}

// ---------------- knobs ----------------
void Knob::paint (juce::Graphics& g)
{
    const float labelH = big ? 22.0f : 16.0f;
    auto area = getLocalBounds().toFloat();
    auto lab = area.removeFromBottom (labelH);
    const float d = juce::jmin (area.getWidth(), area.getHeight()) - 4.0f;
    auto c = area.withSizeKeepingCentre (d, d);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5a62), c.getX() + d * 0.35f, c.getY() + d * 0.3f,
                                             juce::Colour (0xff222226), c.getRight(), c.getBottom(), true));
    g.fillEllipse (c);
    g.setColour (juce::Colours::black); g.drawEllipse (c, 2.0f);
    const auto ctr = c.getCentre();
    const float r1 = d * 0.12f, r2 = d * 0.42f;
    g.setColour (lfm::ink);
    g.drawLine (ctr.x + r1 * std::sin (angle), ctr.y - r1 * std::cos (angle), ctr.x + r2 * std::sin (angle), ctr.y - r2 * std::cos (angle), 3.0f);
    g.setColour (big ? lfm::gold : lfm::muted);
    g.setFont (pixelFont (big ? 15.0f : 11.5f));
    g.drawFittedText (label ? label() : juce::String(), lab.toNearestInt(), juce::Justification::centred, 1);
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    acc += lastY - e.position.y; lastY = e.position.y;
    const float stepPx = big ? 18.0f : 8.0f;               // the mode knob: a bigger step
    while (std::abs (acc) >= stepPx) { const int s = acc > 0 ? 1 : -1; step (s); acc -= stepPx * (float) s; }
}

void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) > 1.0e-6f) step (w.deltaY > 0 ? 1 : -1);
}

// ---------------- buttons ----------------
void FmButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Colour bg = juce::Colour (0xff3a3a40), fg = juce::Colour (0xffbdbdc4);
    if (level >= 3) { bg = red ? juce::Colour (0xffff5a4a) : juce::Colour (0xfffff6c8); fg = red ? juce::Colours::white : juce::Colour (0xff111111); }
    else if (level >= 1) { fg = juce::Colours::white; bg = juce::Colour (0xff4a4a3e); }
    if (down) bg = bg.darker (0.25f);
    g.setColour (bg); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (juce::Colours::black); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (fg); g.setFont (pixelFont (12.0f));
    g.drawFittedText (text, getLocalBounds(), juce::Justification::centred, 1);
}

void FmButton::mouseDown (const juce::MouseEvent&)
{
    down = true;
    if (onClick) onClick();
    else proc.heldButtons.fetch_or (1u << bit);
    repaint();
}

void FmButton::mouseUp (const juce::MouseEvent&)
{
    down = false;
    if (! onClick) proc.heldButtons.fetch_and (~(1u << bit));
    repaint();
}

// ---------------- the window ----------------
LowreyEditor::LowreyEditor (LowreyProcessor& p)
    : AudioProcessorEditor (&p), proc (p), screen (p),
      octDown (p, BTN_OCT_DOWN, "OCT -"), octUp (p, BTN_OCT_UP, "OCT +"), hold (p, BTN_SCL, "HOLD"),
      play (p, BTN_PLAY, "PLAY"), rec (p, BTN_REC, "REC"), lineUp (p, -1, "LINE UP"), lineDown (p, -1, "LINE DOWN"),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    addAndMakeVisible (screen);

    // MODE: every bank and screen, in turn
    modeKnob.big = true;
    modeKnob.label = [this] { const int m = proc.fw.ok() ? proc.fw.getMode() : -1; return m >= 0 ? juce::String (proc.fw.modeName (m)) : juce::String ("MODE"); };
    modeKnob.onTurn = [this] (int d)
    {
        if (! proc.fw.ok()) return;
        const int count = proc.fw.modeCount(), cur = juce::jmax (0, proc.fw.getMode());
        proc.requestMode (((cur + d) % count + count) % count);
    };
    addAndMakeVisible (modeKnob);

    auto knobLabel = [this] (int i) { return [this, i] {
        if (! proc.fw.ok()) return juce::String();
        juce::String s (proc.fw.knobLabel (i));
        if (s == "TEMPO" && proc.followTempo.load()) s = "TEMPO: LOGIC";
        return s; }; };
    algoKnob.label = knobLabel (4);   algoKnob.onTurn = [this] (int d) { proc.encoder[ENC_ALGORITHM] += d; };
    presetKnob.label = knobLabel (5); presetKnob.onTurn = [this] (int d) { proc.encoder[ENC_PRESETS] += d; };
    addAndMakeVisible (algoKnob); addAndMakeVisible (presetKnob);
    for (int i = 0; i < 4; ++i)
    {
        k[i].label = knobLabel (i);
        k[i].onTurn = [this, i] (int d) { proc.encoder[ENC_K1 + i] += d; };
        addAndMakeVisible (k[i]);
    }

    for (auto* b : { &octDown, &octUp, &hold, &play, &rec, &lineUp, &lineDown }) addAndMakeVisible (b);
    rec.red = true;
    lineUp.onClick = [this] { proc.encoder[ENC_SELECT] -= 1; };     // GLOBAL: the line above
    lineDown.onClick = [this] { proc.encoder[ENC_SELECT] += 1; };

    follow.setToggleState (proc.followTempo.load(), juce::dontSendNotification);
    follow.setColour (juce::ToggleButton::textColourId, lfm::ink);
    follow.setColour (juce::ToggleButton::tickColourId, lfm::gold);
    follow.onClick = [this] { proc.followTempo.store (follow.getToggleState()); };
    addAndMakeVisible (follow);

    keyboard.setAvailableRange (36, 96);
    keyboard.setLowestVisibleKey (48);
    keyboard.setKeyWidth (22.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, lfm::gold);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, lfm::gold.withAlpha (0.3f));
    addAndMakeVisible (keyboard);

    if (! proc.fw.ok()) errorText = "Lowrey FM couldn't start its firmware: " + proc.fw.error;
    setSize (830, 690);
    startTimerHz (30);
}

void LowreyEditor::paint (juce::Graphics& g)
{
    g.fillAll (lfm::ground);
    auto body = getLocalBounds().reduced (8).withTrimmedBottom (96).toFloat();
    g.setColour (lfm::body); g.fillRoundedRectangle (body, 12.0f);
    g.setColour (lfm::gold); g.setFont (pixelFont (24.0f));
    g.drawText ("Lowrey FM", 24, 14, 300, 30, juce::Justification::centredLeft);
    g.setColour (lfm::muted); g.setFont (pixelFont (14.0f, false));
    g.drawText (tempoText, getWidth() - 330, 14, 306, 30, juce::Justification::centredRight);
    if (errorText.isNotEmpty())
    {
        g.setColour (juce::Colour (0xfff89470)); g.setFont (pixelFont (14.0f));
        g.drawFittedText (errorText, screen.getBounds().reduced (20), juce::Justification::centred, 6);
    }
}

void LowreyEditor::resized()
{
    screen.setBounds (24, 50, 480, 480);
    const int rx = 524, rw = getWidth() - rx - 24;
    modeKnob.setBounds (rx + rw / 2 - 70, 50, 140, 130);
    algoKnob.setBounds (rx, 194, rw / 2, 96);
    presetKnob.setBounds (rx + rw / 2, 194, rw / 2, 96);
    for (int i = 0; i < 4; ++i) k[i].setBounds (rx + (i % 2) * (rw / 2), 300 + (i / 2) * 104, rw / 2, 96);
    follow.setBounds (rx + 10, 512, rw - 10, 24);

    int bx = 24; const int by = 542, bh = 36;
    auto place = [&] (FmButton& b, int w) { b.setBounds (bx, by, w, bh); bx += w + 8; };
    place (octDown, 84); place (octUp, 84); place (hold, 84);
    const int saveX = bx;
    place (play, 84); place (rec, 84);
    bx = saveX; place (lineUp, 110); place (lineDown, 110);
    keyboard.setBounds (8, getHeight() - 90, getWidth() - 16, 82);
}

void LowreyEditor::timerCallback()
{
    if (! proc.fw.ok()) return;
    screen.refresh();
    const int mode = proc.fw.getMode();
    const juce::String mn = mode >= 0 ? juce::String (proc.fw.modeName (mode)) : juce::String();
    const bool seqScreen = (mn == "DRUM SEQ" || mn == "SEQUENCER"), global = (mn == "GLOBAL");
    play.setVisible (seqScreen); rec.setVisible (seqScreen);          // the cards aren't there: PLAY and REC as buttons
    lineUp.setVisible (global); lineDown.setVisible (global);
    const uint8_t* led = proc.fw.leds();
    octDown.level = led[BTN_OCT_DOWN]; octUp.level = led[BTN_OCT_UP]; hold.level = led[BTN_SCL];
    play.level = (led[BTN_PLAY] || led[41]) ? 3 : 0; play.red = led[41] && ! led[BTN_PLAY];
    rec.level = led[BTN_REC] ? 3 : 0;
    for (auto* b : { &octDown, &octUp, &hold, &play, &rec }) b->repaint();
    for (auto* kn : { &modeKnob, &algoKnob, &presetKnob, &k[0], &k[1], &k[2], &k[3] }) kn->repaint();
    const juce::String t = "TEMPO " + juce::String (proc.fw.getTempo()) + (proc.followTempo.load() ? " (from Logic)" : "");
    if (t != tempoText) { tempoText = t; repaint (getWidth() - 340, 10, 330, 36); }
    if (follow.getToggleState() != proc.followTempo.load()) follow.setToggleState (proc.followTempo.load(), juce::dontSendNotification);
    shownMode = mode;
}
