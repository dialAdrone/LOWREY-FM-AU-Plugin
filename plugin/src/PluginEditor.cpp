#include "PluginEditor.h"
#include "PixelFont.h"

// ---------------- the firmware's letters ----------------
void lfm::pixText (juce::Graphics& g, const juce::String& s, float x, float y, float scale, juce::Colour c)
{
    g.setColour (c);
    for (auto ch : s.toUpperCase())
    {
        const int i = (int) ch - 32;
        if (i > 0 && i < 64)
            for (int r = 0; r < 7; ++r)
                for (int col = 0; col < 5; ++col)
                    if ((font5x7[i][r] >> (4 - col)) & 1)
                        g.fillRect (x + (float) col * scale, y + (float) r * scale, scale, scale);
        x += 6.0f * scale;
    }
}

float lfm::pixWidth (const juce::String& s, float scale) { return (float) s.length() * 6.0f * scale - scale; }

void lfm::pixTextCentred (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float scale, juce::Colour c)
{
    pixText (g, s, std::round (r.getCentreX() - pixWidth (s, scale) * 0.5f), std::round (r.getCentreY() - 3.5f * scale), scale, c);
}

static void box (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge = {}, float w = 0.0f)
{
    g.setColour (fill); g.fillRect (r);
    if (w > 0.0f) { g.setColour (edge); g.drawRect (r, w); }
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
    if (proc.fw.getMode() < 0) { proc.requestMode (0); return; }     // the start screen: on to the LOWREY bank
    const int b = proc.fw.cardButton (x, y);
    if (b >= 0) { heldBit = b; proc.pressButton (b); }   // a card: its button, held while the mouse is down
}

void ScreenView::mouseUp (const juce::MouseEvent&)
{
    if (heldBit >= 0) { proc.releaseButton (heldBit); heldBit = -1; }
}

// ---------------- knobs ----------------
// the fluted body (nine rounded lobes), lit from the top left; a dark bevel; the brushed silver cap; the white line
static void drawKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool skirt)
{
    const float t = angle - juce::MathConstants<float>::halfPi;          // (angle 0: straight up)
    const juce::Colour white (0xfff5f5f0);
    auto at = [c] (float u, float rad) { return juce::Point<float> (c.x + std::cos (u) * rad, c.y + std::sin (u) * rad); };
    if (skirt)
    {
        const float rs = r + 8.0f;
        g.setColour (juce::Colour (0xff0c0c0d)); g.fillEllipse (c.x - rs, c.y - rs, rs * 2, rs * 2);
        g.setColour (juce::Colours::black); g.drawEllipse (c.x - rs, c.y - rs, rs * 2, rs * 2, 2.0f);
        g.setColour (white); g.drawLine (juce::Line<float> (at (t, r * 0.98f), at (t, rs - 2.0f)), 3.0f);
    }
    const int lobes = 9;
    auto edge = [&] (float u)
    {
        float ph = std::fmod ((float) lobes * (u - t) / juce::MathConstants<float>::twoPi, 1.0f);
        if (ph < 0) ph += 1.0f;
        const float x = std::abs (ph - 0.5f) * 2.0f;
        return r * (1.0f - 0.12f * x * x * x);
    };
    juce::Path body;
    for (int i = 0; i <= 360; ++i)
    {
        const float u = juce::MathConstants<float>::twoPi * (float) i / 360.0f;
        const auto p = at (u, edge (u));
        if (i == 0) body.startNewSubPath (p); else body.lineTo (p);
    }
    body.closeSubPath();
    g.setColour (juce::Colour (0xff141416)); g.fillPath (body);
    for (int k = 0; k < lobes; ++k)                                       // each flute's shading
    {
        const float u0 = t + juce::MathConstants<float>::twoPi * (float) k / (float) lobes - juce::MathConstants<float>::pi / (float) lobes;
        juce::Path w; w.startNewSubPath (c);
        for (int j = 0; j <= 16; ++j)
        {
            const float u = u0 + juce::MathConstants<float>::twoPi / (float) lobes * (float) j / 16.0f;
            w.lineTo (at (u, edge (u) * 0.985f));
        }
        w.closeSubPath();
        const float um = u0 + juce::MathConstants<float>::pi / (float) lobes;
        const float lit = juce::jmax (0.0f, std::cos (um + 0.75f * juce::MathConstants<float>::pi));
        const auto v = (juce::uint8) (24 + 34 * std::pow (lit, 1.5f));
        g.setColour (juce::Colour (v, v, (juce::uint8) (v + 3))); g.fillPath (w);
    }
    const float rb = r * 0.70f;                                           // the bevel round the cap
    g.setColour (juce::Colour (0xff0a0a0b)); g.fillEllipse (c.x - rb, c.y - rb, rb * 2, rb * 2);
    if (! skirt) { g.setColour (white); g.drawLine (juce::Line<float> (at (t, r * 0.62f), at (t, r)), 3.0f); }
    const float cr = r * 0.6f;                                            // the brushed silver cap
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8e8e5), c.x, c.y, juce::Colour (0xffa2a29f), c.x + cr, c.y, true));
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
    g.setColour (juce::Colour (0x5ad6d6d2));
    for (float y = -cr + 2.0f; y < cr - 1.0f; y += 3.0f)
    {
        const float h = std::sqrt (juce::jmax (0.0f, cr * cr - y * y)) - 1.0f;
        g.drawHorizontalLine ((int) (c.y + y), c.x - h, c.x + h);
    }
    g.setColour (juce::Colour (0xff787876)); g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 2.0f);
}

void Knob::paint (juce::Graphics& g)
{
    const float r = big ? 42.0f : 28.0f, top = big ? 18.0f : 0.0f;
    const juce::Point<float> c (getWidth() * 0.5f, top + r + 10.0f);
    if (value) angle = (-135.0f + 270.0f * value()) * juce::MathConstants<float>::pi / 180.0f;
    if (big) lfm::pixTextCentred (g, "MODE", { 0, 0, (float) getWidth(), 12 }, 1.0f, lfm::gold);
    drawKnob (g, c, r, angle, big);
    const juce::String l = label ? label() : juce::String();
    const float sc = l.length() > 9 ? 1.0f : 2.0f;
    lfm::pixTextCentred (g, l, { 0, c.y + r + (big ? 18.0f : 12.0f), (float) getWidth(), 16 }, sc, lfm::muted);
}

void Knob::mouseDown (const juce::MouseEvent& e) { lastY = e.position.y; acc = 0; startV = value ? value() : 0.0f; }

void Knob::step (int d) { angle += (float) d * 0.26f; if (onTurn) onTurn (d); repaint(); }

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (value)
    {
        const float v = juce::jlimit (0.0f, 1.0f, startV + (float) -e.getDistanceFromDragStartY() / 160.0f);
        if (onSet) onSet (v);
        angle = (-135.0f + 270.0f * v) * juce::MathConstants<float>::pi / 180.0f;
        repaint();
        return;
    }
    acc += lastY - e.position.y; lastY = e.position.y;
    const float stepPx = big ? 18.0f : 8.0f;               // the mode knob: a bigger step
    while (std::abs (acc) >= stepPx) { const int s = acc > 0 ? 1 : -1; step (s); acc -= stepPx * (float) s; }
}

void Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) < 1.0e-6f) return;
    if (value) { if (onSet) onSet (juce::jlimit (0.0f, 1.0f, value() + (w.deltaY > 0 ? 0.03f : -0.03f))); repaint(); return; }
    step (w.deltaY > 0 ? 1 : -1);
}

// ---------------- buttons ----------------
void PixButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    juce::Colour bg = lit ? lfm::gold : lfm::btn, fg = lit ? lfm::ground : lfm::ink;
    if (! enabled) { bg = lfm::btn.darker (0.3f); fg = lfm::muted.withAlpha (0.4f); }
    if (down) bg = bg.darker (0.3f);
    box (g, r, bg, juce::Colours::black, 2.0f);
    const juce::String s = text ? text() : juce::String();
    lfm::pixTextCentred (g, s, r, lfm::pixWidth (s, 2.0f) > r.getWidth() - 8.0f ? 1.0f : 2.0f, fg);
}

void PixButton::mouseDown (const juce::MouseEvent&) { if (! enabled) return; down = true; if (onPress) onPress(); repaint(); }
void PixButton::mouseUp (const juce::MouseEvent&) { if (! down) return; down = false; if (onRelease) onRelease(); repaint(); }

void PixCheck::paint (juce::Graphics& g)
{
    const bool on = state && state();
    g.setColour (lfm::gold); g.drawRect (juce::Rectangle<float> (4, 4, 14, 14), 2.0f);
    if (on) g.fillRect (juce::Rectangle<float> (8, 8, 6, 6));
    lfm::pixText (g, text, 26, 7, 1.0f, lfm::ink);
}

// ---------------- the monitors ----------------
static const juce::Colour monBg { 0xff101828 };

juce::Rectangle<float> Monitor::tabArea (int t) const
{
    float x = 20.0f;
    for (int i = 0; i < t; ++i) x += lfm::pixWidth (proc.fw.tabName (i), 1.0f) + 9.0f + 4.0f;
    return { x, 46.0f, lfm::pixWidth (proc.fw.tabName (t), 1.0f) + 9.0f, 15.0f };
}

juce::Rectangle<float> Monitor::rowArea (int r) const
{
    return isArp ? juce::Rectangle<float> (14.0f, 50.0f + (float) r * 36.0f, (float) getWidth() - 28.0f, 30.0f)
                 : juce::Rectangle<float> (14.0f, 70.0f + (float) r * 36.0f, (float) getWidth() - 28.0f, 30.0f);
}

juce::Rectangle<float> Monitor::onArea() const { return { (float) getWidth() - 74.0f, 12.0f, 60.0f, 20.0f }; }

void Monitor::paint (juce::Graphics& g)
{
    box (g, getLocalBounds().toFloat(), lfm::bezel);
    box (g, getLocalBounds().toFloat().reduced (6.0f), monBg);
    if (! proc.fw.ok()) return;
    const int t = shownTab();
    lfm::pixText (g, isArp ? "ARP" : "FX", 20, 20, 2.0f, lfm::gold);
    const int on = proc.fw.tabOn (t);
    if (on >= 0)
    {
        auto a = onArea();
        if (on) { box (g, a, lfm::gold); lfm::pixTextCentred (g, "ON", a, 2.0f, lfm::ground); }
        else { box (g, a, monBg, lfm::dim, 2.0f); lfm::pixTextCentred (g, "OFF", a, 2.0f, lfm::muted); }
    }
    if (! isArp)
        for (int i = 0; i < 7; ++i)
        {
            auto a = tabArea (i);
            const bool sel = i == tab;
            box (g, a, sel ? lfm::gold : monBg, lfm::rule, 1.0f);
            lfm::pixText (g, proc.fw.tabName (i), a.getX() + 5.0f, a.getY() + 4.0f, 1.0f, sel ? lfm::ground : (proc.fw.tabOn (i) == 1 ? lfm::ink : lfm::muted));
        }
    for (int r = 0; r < 4; ++r)
    {
        const int p = proc.fw.tabParam (t, r);
        if (p < 0) continue;
        auto a = rowArea (r);
        const juce::Colour nameCol = on == 0 ? lfm::muted : lfm::ink;
        lfm::pixText (g, proc.fw.paramName (p), a.getX(), a.getY() + 2.0f, 2.0f, nameCol);
        const juce::String val (proc.fw.paramText (p));
        if (isArp)
            lfm::pixText (g, val, a.getX() + 110.0f, a.getY() + 2.0f, 2.0f, on == 0 ? lfm::muted : lfm::gold);
        else
        {
            const juce::Rectangle<float> bar (a.getX() + 92.0f, a.getY() + 1.0f, 128.0f, 14.0f);
            box (g, bar, lfm::ground, lfm::rule, 2.0f);
            const float v = juce::jlimit (0.0f, 1.0f, proc.fw.paramGet (p));
            box (g, { bar.getX() + 2.0f, bar.getY() + 2.0f, std::round (124.0f * v), 10.0f }, on == 0 ? lfm::dim : lfm::gold);
            lfm::pixText (g, val, bar.getRight() + 6.0f, a.getY() + 4.0f, 1.0f, lfm::ink);
        }
    }
    lfm::pixText (g, isArp ? "DRAG A VALUE UP OR DOWN TO CHANGE" : "DRAG A BAR  CLICK A TAB: PICK EFFECT",
                  20, (float) getHeight() - 26.0f, 1.0f, lfm::muted);
}

void Monitor::mouseDown (const juce::MouseEvent& e)
{
    if (! proc.fw.ok()) return;
    downAt = e.position; moved = false; dragParam = -1;
    if (onArea().contains (e.position) && proc.fw.tabOn (shownTab()) >= 0) { proc.command (LowreyProcessor::cmdTab, shownTab()); return; }
    if (! isArp)
        for (int i = 0; i < 7; ++i)
            if (tabArea (i).expanded (2.0f).contains (e.position)) { tab = i; repaint(); if (changed) changed(); return; }
    for (int r = 0; r < 4; ++r)
        if (rowArea (r).contains (e.position))
        {
            dragParam = proc.fw.tabParam (shownTab(), r);
            if (dragParam >= 0) dragStart = proc.fw.paramGet (dragParam);
            return;
        }
}

void Monitor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragParam < 0) return;
    const auto d = e.position - downAt;
    if (! moved && std::abs (d.x) + std::abs (d.y) < 3.0f) return;
    moved = true;
    const int steps = proc.fw.paramSteps (dragParam);
    float v = juce::jlimit (0.0f, 1.0f, dragStart + (d.x - d.y) / (steps > 0 ? 24.0f * (float) (steps - 1) : 180.0f));
    if (steps > 1) v = std::round (v * (float) (steps - 1)) / (float) (steps - 1);
    proc.command (LowreyProcessor::cmdParam, dragParam, v);
}

void Monitor::mouseUp (const juce::MouseEvent& e)
{
    if (dragParam < 0 || moved) { dragParam = -1; return; }
    const int steps = proc.fw.paramSteps (dragParam);
    if (steps > 1)                                    // a click: the next step (round again at the end)
    {
        int i = (int) std::round (dragStart * (float) (steps - 1)) + 1;
        if (i >= steps) i = 0;
        proc.command (LowreyProcessor::cmdParam, dragParam, (float) i / (float) (steps - 1));
    }
    else if (! isArp)                                 // a click on a bar: there
    {
        const float bx = rowArea (0).getX() + 94.0f;
        if (e.position.x >= bx - 4.0f && e.position.x <= bx + 128.0f)
            proc.command (LowreyProcessor::cmdParam, dragParam, juce::jlimit (0.0f, 1.0f, (e.position.x - bx) / 124.0f));
    }
    dragParam = -1;
}

// ---------------- the meter ----------------
void Meter::paint (juce::Graphics& g)
{
    box (g, getLocalBounds().toFloat(), lfm::bezel);
    box (g, getLocalBounds().toFloat().reduced (6.0f), monBg);
    lfm::pixText (g, "OUT", 20, 20, 2.0f, lfm::muted);
    for (int c = 0; c < 2; ++c)
    {
        const float y = 44.0f + (float) c * 16.0f;
        lfm::pixText (g, c == 0 ? "L" : "R", 20, y + 2.0f, 1.0f, lfm::ink);
        const float db = level[c] > 1.0e-6f ? 20.0f * std::log10 (level[c]) : -100.0f;
        for (int q = 0; q < 24; ++q)
        {
            const bool lit = db > -48.0f + 48.0f * (float) q / 24.0f;
            const juce::Colour col = ! lit ? juce::Colour (0xff3c281e) : q < 18 ? lfm::gold : q < 22 ? juce::Colour (0xffe69628) : juce::Colour (0xffdc3c32);
            g.setColour (col); g.fillRect (34.0f + (float) q * 9.5f, y, 7.0f, 10.0f);
        }
    }
}

// ---------------- the panel ----------------
static const char* const BANK_NAMES[] = { "LOWREY", "THRIFT", "GLITCH", "SHAPES", "XYLO", "POCKET", "FARFISA", "OMNI", "HAMMOND", "RHYTHM" };

bool Panel::isBank (int mode) const
{
    if (mode < 0 || ! proc.fw.ok()) return false;
    const juce::String n (proc.fw.modeName (mode));
    for (auto* b : BANK_NAMES) if (n == b) return true;
    return false;
}

// MODE: the banks, in turn (the effects and the ARP are in their monitors; no sequencers - the DAW sequences)
void Panel::stepMode (int d)
{
    if (! proc.fw.ok()) return;
    const int count = proc.fw.modeCount();
    int m = isBank (proc.fw.getMode()) ? proc.fw.getMode() : lastMain;
    for (int i = 0; i < count; ++i)
    {
        m = ((m + d) % count + count) % count;
        if (isBank (m)) break;
    }
    proc.requestMode (m);
}

void Panel::fwButton (PixButton& b, int bit)
{
    b.onPress = [this, bit] { proc.pressButton (bit); };
    b.onRelease = [this, bit] { proc.releaseButton (bit); };
}

Panel::Panel (LowreyProcessor& p)
    : proc (p), screen (p), fx (p, false), arp (p, true),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    addAndMakeVisible (screen);
    screen.setBounds (26, 58, 480, 480);
    addAndMakeVisible (fx);  fx.setBounds (528, 52, 300, 236);
    addAndMakeVisible (arp); arp.setBounds (528, 296, 300, 236);
    fx.changed = [this] { fxBtn.repaint(); };
    addAndMakeVisible (meter); meter.setBounds (548, 548, 280, 82);

    // the knobs: MODE; TEMPO (ALGORITHM) and MELLO; the bank's four, as on its screen (K1 K3 / K2 K4)
    const int kx = 840, kw = W - 24 - kx;
    modeKnob.big = true;
    modeKnob.label = [this] { const int m = proc.fw.ok() ? proc.fw.getMode() : -1; return m >= 0 ? juce::String (proc.fw.modeName (m)) : juce::String ("MODE"); };
    modeKnob.onTurn = [this] (int d) { stepMode (d); };
    modeKnob.setBounds (kx + kw / 2 - 90, 48, 180, 170);
    tempoKnob.label = [this] { return proc.fw.ok() ? juce::String (proc.fw.algoLabel()) : juce::String ("TEMPO"); };
    tempoKnob.onTurn = [this] (int d) { proc.encoder[ENC_ALGORITHM] += d; if (juce::String (proc.fw.algoLabel()) == "TEMPO") proc.followTempo.store (false); };
    tempoKnob.setBounds (kx, 224, kw / 2, 104);
    melloKnob.label = [] { return juce::String ("MELLO"); };
    melloKnob.value = [this] { return proc.fw.ok() ? proc.fw.paramGet (25) : 0.0f; };
    melloKnob.onSet = [this] (float v) { proc.command (LowreyProcessor::cmdParam, 25, v); };
    melloKnob.setBounds (kx + kw / 2, 224, kw / 2, 104);
    static const int KPOS[4] = { 0, 2, 1, 3 };        // K1 REV, K2 DLY, K3 DEC, K4 FLT: placed REV DEC / DLY FLT
    for (int i = 0; i < 4; ++i)
    {
        k[i].label = [this, i] { return proc.fw.ok() ? juce::String (proc.fw.knobLabel (i)) : juce::String(); };
        k[i].onTurn = [this, i] (int d) { proc.encoder[ENC_K1 + i] += d; };
        const int pos = KPOS[i];
        k[i].setBounds (kx + (pos % 2) * (kw / 2), 334 + (pos / 2) * 112, kw / 2, 104);
    }
    for (auto* kn : { &modeKnob, &tempoKnob, &melloKnob, &k[0], &k[1], &k[2], &k[3] }) addAndMakeVisible (kn);

    // the buttons
    octDown.text = [] { return juce::String ("OCT -"); }; fwButton (octDown, BTN_OCT_DOWN);
    octUp.text = [] { return juce::String ("OCT +"); };   fwButton (octUp, BTN_OCT_UP);
    hold.text = [] { return juce::String ("HOLD"); };     fwButton (hold, BTN_SCL);
    octDown.setBounds (24, 548, 96, 34); octUp.setBounds (128, 548, 96, 34); hold.setBounds (232, 548, 96, 34);
    fxBtn.text = [] { return juce::String ("FX"); };          // (lit: the effect picked in the FX monitor is on)
    fxBtn.onPress = [this] { if (proc.fw.tabOn (fx.tab) >= 0) proc.command (LowreyProcessor::cmdTab, fx.tab); };
    arpBtn.text = [] { return juce::String ("ARP"); };        // (lit: the ARP on)
    arpBtn.onPress = [this] { proc.command (LowreyProcessor::cmdTab, arp.arpTab); };
    fxBtn.setBounds (344, 548, 90, 34); arpBtn.setBounds (442, 548, 90, 34);

    // the organs' own (FARFISA: VIB and BOOSTER; HAMMOND: LESLIE) - only there
    ctxA.onPress = [this] { proc.encoder[ENC_PRESETS] -= 1; };
    ctxB.onPress = [this] { proc.encoder[ENC_PRESETS] += 1; };
    ctxC.onPress = [this] { proc.command (LowreyProcessor::cmdBoost); };
    ctxA.text = [this] { return juce::String (proc.fw.ok() && proc.fw.ctx() == 2 ? "< LESLIE" : "< VIB"); };
    ctxB.text = [this] { return juce::String (proc.fw.ok() && proc.fw.ctx() == 2 ? "LESLIE >" : "VIB >"); };
    ctxC.text = [this] { return "BOOST: " + juce::String (proc.fw.ok() ? proc.fw.ctxText (1) : ""); };

    // PLAY: the RHYTHM bank's beats stopped or started; TAP: the tempo, tapped
    play.text = [] { return juce::String ("PLAY"); };
    play.onPress = [this] { proc.command (LowreyProcessor::cmdBeat); };
    tap.text = [] { return juce::String ("TAP"); };
    tap.onPress = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (! taps.empty() && now - taps.back() > 2.0) taps.clear();
        taps.push_back (now);
        if (taps.size() > 5) taps.erase (taps.begin());
        if (taps.size() >= 2)
        {
            const double bpm = 60.0 * (double) (taps.size() - 1) / (taps.back() - taps.front());
            proc.followTempo.store (false);
            proc.command (LowreyProcessor::cmdTempo, 0, (float) juce::jlimit (40.0, 240.0, bpm));
        }
    };
    play.setBounds (kx, 548, kw / 2 - 4, 34); tap.setBounds (kx + kw / 2 + 4, 548, kw / 2 - 4, 34);
    for (auto* b : { &octDown, &octUp, &hold, &fxBtn, &arpBtn, &ctxA, &ctxB, &ctxC, &play, &tap }) addAndMakeVisible (b);

    follow.text = "FOLLOW DAW TEMPO";
    follow.state = [this] { return proc.followTempo.load(); };
    follow.onClick = [this] { proc.followTempo.store (! proc.followTempo.load()); };
    follow.setBounds (kx, 598, kw, 24);
    addAndMakeVisible (follow);

    keyboard.setAvailableRange (36, 96);
    keyboard.setLowestVisibleKey (36);
    keyboard.setKeyWidth ((float) (W - 20) / 36.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffeee8d8));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff111111));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff111111));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, lfm::gold);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, lfm::gold.withAlpha (0.3f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setBounds (10, H - 96, W - 20, 86);
    addAndMakeVisible (keyboard);

    if (! proc.fw.ok()) errorText = "LOWREY FM COULDN'T START ITS FIRMWARE: " + proc.fw.error;
    setSize (W, H);
}

void Panel::paint (juce::Graphics& g)
{
    g.fillAll (lfm::ground);
    box (g, { 8, 8, (float) W - 17, (float) H - 116 }, lfm::panel, lfm::rule, 4.0f);
    lfm::pixText (g, "LOWREY FM V 1.4", 28, 22, 3.0f, lfm::gold);
    lfm::pixText (g, tempoText, (float) W - 28.0f - lfm::pixWidth (tempoText, 2.0f), 26, 2.0f, lfm::muted);
    box (g, { 20, 52, 492, 492 }, lfm::bezel);
    box (g, { 8, (float) H - 98, (float) W - 17, 90 }, juce::Colour (0xff0a0a0a));
    if (ctxText.isNotEmpty())                         // (the organs: what the two buttons have it on)
    {
        const float x = shownCtx == 2 ? 284.0f : 236.0f;
        lfm::pixText (g, ctxText.upToFirstOccurrenceOf (":", false, false), x, 600, 1.0f, lfm::muted);
        lfm::pixText (g, ctxText.fromFirstOccurrenceOf (": ", false, false), x, 614, 1.0f, lfm::gold);
    }
    lfm::pixText (g, "FREE TO USE, VENMO: @WINGNUTMUSEUM TO DONATE", 844, 630, 1.0f, lfm::gold);
    if (errorText.isNotEmpty()) lfm::pixText (g, errorText, 40, 280, 1.0f, juce::Colour (0xfff89470));
}

void Panel::tick()
{
    if (! proc.fw.ok()) return;
   #ifdef LFM_BENCH
    {   // (the test bench only: no sound card there - the audio blocks run from here)
        juce::AudioBuffer<float> b (2, 1470); juce::MidiBuffer mb; proc.processBlock (b, mb);
    }
   #endif
    screen.refresh();
    const int mode = proc.fw.getMode();
    if (mode >= 0 && ! isBank (mode)) proc.command (LowreyProcessor::cmdHome);   // (the bank always on the big screen)
    if (isBank (mode)) lastMain = mode;

    const uint8_t* led = proc.fw.leds();
    octDown.lit = led[BTN_OCT_DOWN] != 0; octUp.lit = led[BTN_OCT_UP] != 0; hold.lit = led[BTN_SCL] != 0;
    const int fo = proc.fw.tabOn (fx.tab);
    fxBtn.lit = fo == 1; fxBtn.enabled = fo >= 0;
    arpBtn.lit = proc.fw.tabOn (arp.arpTab) == 1;
    play.lit = proc.fw.beatOn() != 0;

    // the organs' buttons
    const int c = proc.fw.ctx();
    const juce::String ct = c == 1 ? "VIBRATO: " + juce::String (proc.fw.ctxText (0)) : c == 2 ? "LESLIE: " + juce::String (proc.fw.ctxText (0)) : juce::String();
    if (c != shownCtx)
    {
        shownCtx = c;
        ctxA.setVisible (c != 0); ctxB.setVisible (c != 0); ctxC.setVisible (c == 1);
        const int w = c == 2 ? 120 : 96;
        ctxA.setBounds (24, 594, w, 34); ctxB.setBounds (32 + w, 594, w, 34);
        ctxC.setBounds (344, 594, 188, 34);
    }
    if (ct != ctxText) { ctxText = ct; }

    for (int ch = 0; ch < 2; ++ch)                    // the meter: the peak, falling back
    {
        const float pk = proc.peak[ch].exchange (0.0f);
        meter.level[ch] = juce::jmax (pk, meter.level[ch] * 0.8f);
    }

    const juce::String t = "TEMPO " + juce::String (proc.fw.getTempo()) + (proc.followTempo.load() ? " (FROM DAW)" : "");
    tempoText = t;
    // (everything repainted, 30 times a second: the screen, the monitors, the knobs' words)
    for (auto* comp : std::initializer_list<juce::Component*> { &fx, &arp, &meter, &modeKnob, &tempoKnob, &melloKnob, &k[0], &k[1], &k[2], &k[3],
                                                                &octDown, &octUp, &hold, &fxBtn, &arpBtn, &ctxA, &ctxB, &ctxC, &play, &follow })
        comp->repaint();
    repaint (0, 0, W, 50); repaint (20, 590, 330, 40);
}

// ---------------- the window: the panel, scaled ----------------
LowreyEditor::LowreyEditor (LowreyProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (Panel::W / 2, Panel::H / 2, Panel::W * 2, Panel::H * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) Panel::W / (double) Panel::H);
    setSize (Panel::W * 9 / 10, Panel::H * 9 / 10);
    startTimerHz (30);
}

void LowreyEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) Panel::W));
}
