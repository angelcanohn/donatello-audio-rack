#include "PluginEditor.h"

using namespace vu;

static constexpr int kW = 1240, kH = 846;

/* ======================================================================= KnobBox */
KnobBox::KnobBox (const juce::String& caption, const juce::String& lo, const juce::String& hi,
                  juce::Colour accent, bool darkText, float capH)
    : cap (caption), loT (lo), hiT (hi), acc (accent), dark (darkText), capHeight (capH)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (juce::degreesToRadians (-228.f) + juce::MathConstants<float>::halfPi,
                                juce::degreesToRadians (48.f) + juce::MathConstants<float>::halfPi, true);
    addAndMakeVisible (slider);
}
void KnobBox::resized()
{
    const int capH = plaqueStyle ? (int) capHeight + 11 : (int) capHeight + 4;
    const int d = juce::jmin (getWidth(), getHeight() - capH - 12);
    slider.setBounds ((getWidth() - d) / 2, 0, d, d);
}
void KnobBox::paint (juce::Graphics& g)
{
    const auto kb = slider.getBounds().toFloat();
    const float rngY = kb.getBottom() - kb.getHeight() * 0.12f;
    const juce::Colour rc = dark ? juce::Colour (0xff3a2503).withAlpha (0.72f)
                                 : (plaqueStyle ? col::inkSoft() : juce::Colours::white.withAlpha (0.62f));
    if (loT.isNotEmpty() || hiT.isNotEmpty())
    {
        const float fh2 = juce::jmax (8.f, kb.getWidth() * 0.095f);
        g.setColour (rc); g.setFont (font (fh2));
        const float half = (float) getWidth() * 0.5f - 3.f;
        g.drawText (loT, juce::Rectangle<float> (2.f, rngY, half, 13.f), juce::Justification::centredLeft);
        g.drawText (hiT, juce::Rectangle<float> ((float) getWidth() - half - 2.f, rngY, half, 13.f), juce::Justification::centredRight);
    }
    const float cy = kb.getBottom() + 4.f;
    const juce::Rectangle<float> cr (0.f, cy, (float) getWidth(), capHeight + 9.f);
    if (plaqueStyle)
    {
        const float tw = juce::jmin ((float) getWidth(), font (capHeight, true, true).getStringWidthFloat (cap) + 30.f);
        plaque (g, cr.withSizeKeepingCentre (tw, capHeight + 9.f), cap, capHeight, tw > 78.f);
    }
    else
    {
        const juce::Colour tc = dark ? juce::Colour (0xff3a2503) : juce::Colour (0xfff3e8cc);
        if (! dark) { g.setColour (juce::Colours::black.withAlpha (0.45f)); spaced (g, cap, cr.translated (0, 1.6f), capHeight, juce::Colours::black.withAlpha (0.45f), 0.9f, true, true); }
        spaced (g, cap, cr, capHeight, tc, 0.9f, true, true);
    }
    if (valT.isNotEmpty())
    {
        g.setColour (dark ? juce::Colour (0xff3a2503).withAlpha (0.8f) : col::inkSoft());
        g.setFont (font (juce::jmax (9.5f, kb.getWidth() * 0.11f), true));
        g.drawText (valT, juce::Rectangle<float> (0.f, cy + capHeight + 10.f, (float) getWidth(), 14.f), juce::Justification::centred);
    }
}

/* ================================================================ PowerButton */
void PowerButton::paintButton (juce::Graphics& g, bool hover, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (1.f);
    const bool byp = getToggleState();
    const juce::Colour c1 = byp ? juce::Colour (0xff5b5f66) : juce::Colour (0xffff7a3d);
    const juce::Colour c2 = byp ? juce::Colour (0xff2b2e33) : juce::Colour (0xff8c2409);
    if (! byp) { g.setColour (juce::Colour (0xffff641e).withAlpha (0.38f)); g.fillEllipse (r.expanded (r.getWidth() * 0.16f)); }
    juce::ColourGradient gr (c1, r.getX() + r.getWidth() * 0.36f, r.getY() + r.getHeight() * 0.3f, c2, r.getRight(), r.getBottom(), true);
    g.setGradientFill (gr); g.fillEllipse (r);
    g.setColour (juce::Colour (0xff2a1206)); g.drawEllipse (r.reduced (1.f), 2.f);
    if (hover) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (r); }
    const float cx = r.getCentreX(), cy = r.getCentreY(), rr = r.getWidth() * 0.25f, th = r.getWidth() * 0.055f;
    g.setColour (juce::Colour (0xfffff3e2));
    g.drawLine (cx, cy - rr * 1.25f, cx, cy - rr * 0.1f, th);
    juce::Path arc; arc.addCentredArc (cx, cy, rr, rr, 0.f, juce::degreesToRadians (-128.f), juce::degreesToRadians (128.f), true);
    g.strokePath (arc, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/* ================================================================== TapButton */
void TapButton::paintButton (juce::Graphics& g, bool hover, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    juce::ColourGradient gr (juce::Colour (0xffffc451), r.getCentreX(), r.getY(), juce::Colour (0xffc4660a), r.getCentreX(), r.getBottom(), false);
    gr.addColour (0.48, juce::Colour (0xffef8f17));
    g.setGradientFill (gr); g.fillRoundedRectangle (r, 10.f);
    g.setColour (juce::Colour (0xff7a4305)); g.drawRoundedRectangle (r, 10.f, 1.8f);
    g.setColour (juce::Colour (0xffffebb4).withAlpha (0.55f)); g.drawLine (r.getX() + 10, r.getY() + 2.f, r.getRight() - 10, r.getY() + 2.f, 2.4f);
    if (hover && ! down) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 10.f); }
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.15f)); g.fillRoundedRectangle (r, 10.f); }

    /* ondas del icono */
    const float cx = r.getCentreX(), cy = r.getY() + r.getHeight() * 0.30f, u = r.getHeight() * 0.075f;
    g.setColour (juce::Colour (0xff5e3304));
    g.fillEllipse (cx - u * 0.42f, cy - u * 0.42f, u * 0.84f, u * 0.84f);
    for (int k = 1; k <= 2; ++k)
    {
        juce::Path pL, pR; const float rr = u * (0.9f + k * 0.85f);
        pL.addCentredArc (cx, cy, rr, rr, 0.f, juce::degreesToRadians (150.f), juce::degreesToRadians (210.f), true);
        pR.addCentredArc (cx, cy, rr, rr, 0.f, juce::degreesToRadians (-30.f), juce::degreesToRadians (30.f), true);
        const auto st = juce::PathStrokeType (u * 0.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colour (0xff5e3304).withAlpha (k == 1 ? 1.f : 0.6f));
        g.strokePath (pL, st); g.strokePath (pR, st);
    }
    spaced (g, "TAP", r.withY (r.getY() + r.getHeight() * 0.44f).withHeight (r.getHeight() * 0.3f),
            juce::jmin (25.f, r.getHeight() * 0.25f), juce::Colour (0xff2b1702), 1.2f, true, true);
    g.setColour (juce::Colour (0xff5e3304));
    g.setFont (font (juce::jmax (8.5f, r.getHeight() * 0.095f)));
    g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92 NEAREST BPM"),
                r.withY (r.getBottom() - r.getHeight() * 0.24f).withHeight (r.getHeight() * 0.18f), juce::Justification::centred);
}

/* ================================================================= WaveButton */
void ACDelayEditor::WaveButton::paintButton (juce::Graphics& g, bool hover, bool down)
{
    vu::VButton::paintButton (g, hover, down);
    const auto r = getLocalBounds().toFloat().reduced (7.f, 8.f);
    const juce::Colour c = getToggleState() ? juce::Colour (0xff2b1703) : col::plaque();
    g.setColour (c);
    juce::Path p;
    const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY();
    if (kind == 0)
    {
        p.startNewSubPath (x0, ym);
        const int N = 24;
        for (int i = 0; i <= N; ++i)
        { const float t = (float) i / N; p.lineTo (x0 + (x1 - x0) * t, ym - std::sin (t * juce::MathConstants<float>::twoPi) * r.getHeight() * 0.46f); }
    }
    else if (kind == 1)
    { p.startNewSubPath (x0, y1); p.lineTo (x0 + (x1 - x0) * 0.25f, y0); p.lineTo (x0 + (x1 - x0) * 0.5f, y1);
      p.lineTo (x0 + (x1 - x0) * 0.75f, y0); p.lineTo (x1, y1); }
    else
    { p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + (x1 - x0) * 0.5f, y0);
      p.lineTo (x0 + (x1 - x0) * 0.5f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); }
    g.strokePath (p, juce::PathStrokeType (2.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/* ======================================================================= UnitTab */
UnitTab::UnitTab (int idx, ACDelayProcessor& p) : juce::Button ("tab"), i (idx), proc (p)
{
    setClickingTogglesState (false);
}
void UnitTab::paintButton (juce::Graphics& g, bool hover, bool)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const bool unitOn = proc.vb (ac::pid (i, "on"));
    if (on)
    {
        juce::ColourGradient gr (juce::Colour (0xffffb23c), 0, r.getY(), juce::Colour (0xffb35a06), 0, r.getBottom(), false);
        gr.addColour (0.55, juce::Colour (0xffe07a10));
        g.setGradientFill (gr); g.fillRoundedRectangle (r, 9.f);
        g.setColour (col::amberHi().withAlpha (0.3f)); g.drawRoundedRectangle (r.expanded (1.8f), 10.f, 2.6f);
        g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawLine (r.getX() + 9, r.getY() + 1.8f, r.getRight() - 9, r.getY() + 1.8f, 2.f);
    }
    else
    {
        juce::ColourGradient gr (juce::Colour (0xff3c372e), 0, r.getY(), juce::Colour (0xff221e18), 0, r.getBottom(), false);
        g.setGradientFill (gr); g.fillRoundedRectangle (r, 9.f);
        g.setColour (juce::Colour (0xff0d0b08)); g.drawRoundedRectangle (r, 9.f, 1.f);
        g.setColour (juce::Colours::white.withAlpha (0.15f)); g.drawLine (r.getX() + 9, r.getY() + 1.4f, r.getRight() - 9, r.getY() + 1.4f, 1.4f);
    }
    if (hover && ! on) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (r, 9.f); }

    const float lx = r.getX() + 15.f;
    lamp (g, juce::Rectangle<float> (lx, r.getCentreY() - 6.f, 12.f, 12.f), unitOn,
          on ? juce::Colour (0xffffe6a8) : ac::unitColour (i));

    const juce::Colour nc = on ? juce::Colour (0xff2a1703) : juce::Colour (0xff7d7362);
    const juce::Colour sc = on ? juce::Colour (0xff6b3c06) : juce::Colour (0xff5e5649);
    g.setColour (nc); g.setFont (font (16.f));
    g.drawText (ac::unitName (i), juce::Rectangle<float> (lx + 22.f, r.getY() + 9.f, 200.f, 19.f), juce::Justification::centredLeft);
    g.setColour (sc); g.setFont (font (9.5f));
    g.drawText (ac::unitSub (i), juce::Rectangle<float> (lx + 23.f, r.getY() + 28.f, 200.f, 14.f), juce::Justification::centredLeft);

    g.setColour (nc); g.setFont (font (18.f));
    g.drawText (mix, juce::Rectangle<float> (r.getRight() - 94.f, r.getY() + 8.f, 80.f, 20.f), juce::Justification::centredRight);
    g.setColour (sc); g.setFont (font (8.5f));
    g.drawText ("MIX", juce::Rectangle<float> (r.getRight() - 94.f, r.getY() + 28.f, 80.f, 13.f), juce::Justification::centredRight);
    if (! unitOn) { g.setColour (juce::Colours::black.withAlpha (0.34f)); g.fillRoundedRectangle (r, 9.f); }
}

/* ======================================================================= LedDisplay */
LedDisplay::LedDisplay (ACDelayProcessor& p) : proc (p)
{
    for (auto* s : { &sideL, &sideR })
    {
        s->setSliderStyle (juce::Slider::LinearBarVertical);
        s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s->setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        s->setColour (juce::Slider::backgroundColourId, juce::Colours::transparentBlack);
        s->setVelocityBasedMode (false);
        addAndMakeVisible (*s);
    }
}
void LedDisplay::resized()
{
    const auto r = getLocalBounds();
    const int cw = r.getWidth() / 4;
    sideL.setBounds (r.getX() + 6, r.getY() + 6, cw - 8, r.getHeight() - 12);
    sideR.setBounds (r.getRight() - cw + 2, r.getY() + 6, cw - 8, r.getHeight() - 12);
}
void LedDisplay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    recess (g, r, 12.f);
    const float cw = r.getWidth() / 4.f;
    const juce::Rectangle<float> cL (r.getX(), r.getY(), cw, r.getHeight());
    const juce::Rectangle<float> cR (r.getRight() - cw, r.getY(), cw, r.getHeight());
    const juce::Rectangle<float> cC (r.getX() + cw, r.getY(), r.getWidth() - cw * 2.f, r.getHeight());

    const float dim = dualActive ? 1.f : 0.45f;
    auto side = [&] (juce::Rectangle<float> c, const char* tag, int which)
    {
        const float a = (which == 1 && ! dualActive) ? dim : 1.f;
        g.setOpacity (1.f);
        const juce::Colour base = col::led().withAlpha (a);
        g.setFont (font (26.f, true, true)); g.setColour (base);
        g.drawText (tag, c.withHeight (30.f).translated (0, r.getHeight() * 0.13f), juce::Justification::centred);
        const juce::String num = sideNum ? sideNum (which) : juce::String();
        const juce::String txt = sideText ? sideText (which) : juce::String();
        g.setColour (base); g.setFont (font (34.f, true, true));
        g.drawText (num, c.withHeight (38.f).translated (0, r.getHeight() * 0.33f), juce::Justification::centred);
        g.setFont (font (21.f, true, true));
        g.drawText (txt, c.withHeight (26.f).translated (0, r.getHeight() * 0.62f), juce::Justification::centred);
    };
    side (cL, "L", 0);
    side (cR, "R", 1);

    /* separadores */
    for (float x : { r.getX() + cw, r.getRight() - cw })
    {
        juce::ColourGradient gr (juce::Colours::transparentBlack, x, r.getY() + 8.f,
                                 col::led().withAlpha (0.4f), x, r.getCentreY(), false);
        gr.addColour (1.0, juce::Colours::transparentBlack);
        g.setGradientFill (gr); g.fillRect (x - 1.f, r.getY() + 10.f, 2.f, r.getHeight() - 20.f);
    }

    const juce::String bpm = juce::String (proc.shownBpm.load(), 1);
    ledText (g, bpm.upToFirstOccurrenceOf (".", false, false),
             cC.withHeight (74.f).translated (0, r.getHeight() * 0.15f), 68.f);
    ledText (g, "BPM", cC.withHeight (28.f).translated (0, r.getHeight() * 0.62f), 23.f, juce::Justification::centred, 0.7f);

    /* lineas de barrido y reflejo del cristal */
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    for (float y = r.getY() + 4; y < r.getBottom() - 3; y += 3) g.fillRect (r.getX() + 3, y, r.getWidth() - 6, 1.f);
    juce::ColourGradient gl (juce::Colours::white.withAlpha (0.12f), r.getX(), r.getY(),
                             juce::Colours::transparentWhite, r.getX() + r.getWidth() * 0.4f, r.getY() + r.getHeight() * 0.5f, false);
    g.setGradientFill (gl); g.fillRoundedRectangle (r.reduced (3.f), 10.f);
}

/* ======================================================================= Timeline */
Timeline::Timeline (ACDelayProcessor& p) : proc (p) { startTimerHz (12); }
void Timeline::timerCallback()
{
    bool dirty = false;
    for (int u = 0; u < ac::kUnits; ++u)
        for (int s = 0; s < 2; ++s)
        {
            const float t = proc.liveTime[u][s].load();
            if (std::fabs (t - shown[u][s]) > 0.0005f) { shown[u][s] = t; dirty = true; }
        }
    if (dirty) repaint();
}
void Timeline::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    recess (g, r, 9.f);
    const float L = r.getX() + 30.f, R = r.getRight() - 14.f, mid = r.getCentreY();
    const float T = 3.0f;
    auto X = [&] (float t) { return L + (R - L) * (t / T); };

    g.setColour (col::led().withAlpha (0.16f)); g.drawLine (L, mid, R, mid, 1.f);
    g.setColour (col::led().withAlpha (0.45f)); g.setFont (font (10.f));
    g.drawText ("L", juce::Rectangle<float> (r.getX() + 8.f, r.getY() + 8.f, 16.f, 14.f), juce::Justification::centredLeft);
    g.drawText ("R", juce::Rectangle<float> (r.getX() + 8.f, r.getBottom() - 26.f, 16.f, 14.f), juce::Justification::centredLeft);
    for (float t = 0; t <= 3.001f; t += 0.5f)
    {
        g.setColour (col::led().withAlpha (0.09f)); g.drawLine (X (t), r.getY() + 8.f, X (t), r.getBottom() - 18.f, 1.f);
        g.setColour (col::led().withAlpha (0.4f)); g.setFont (font (9.f));
        g.drawText (juce::String (t, 1) + "s", juce::Rectangle<float> (X (t) - 20.f, r.getBottom() - 17.f, 40.f, 13.f), juce::Justification::centred);
    }
    g.setColour (juce::Colour (0xffffdca0).withAlpha (0.6f)); g.drawLine (X (0), r.getY() + 10.f, X (0), r.getBottom() - 20.f, 2.5f);

    const float hMax = (r.getHeight() - 42.f) * 0.5f;
    for (int u = 0; u < ac::kUnits; ++u)
    {
        if (! proc.vb (ac::pid (u, "on"))) continue;
        const float mix = juce::jlimit (0.f, 1.f, proc.v (ac::pid (u, "mix")) * 0.01f);
        if (mix <= 0.002f) continue;
        const float fb = juce::jlimit (0.f, 0.985f, proc.v (ac::pid (u, "fb")) * 0.01f);
        const auto c = ac::unitColour (u);
        const int mode = proc.vi (ac::pid (u, "mode"));
        const float tL = shown[u][0], tR = shown[u][1];
        float lvl = mix;
        for (int k = 1; k <= 20; ++k)
        {
            lvl *= (k == 1 ? 1.f : fb);
            if (lvl < 0.012f) break;
            const bool left = (mode == 1) ? (k % 2 == 1) : true;
            const bool both = (mode != 1);
            const float t = (mode == 2 && ! left) ? tR * (float) k : (left ? tL : tR) * (float) k;
            const float tt = (mode == 2) ? tL * (float) k : t;
            if (tt > T) break;
            const float h = 5.f + hMax * 0.85f * lvl;
            const float x = X (tt);
            g.setColour (c.withAlpha (juce::jlimit (0.25f, 1.f, 0.3f + 0.65f * lvl)));
            if (both) { g.drawLine (x, mid - h, x, mid - 2.f, 4.f); if (mode != 2) g.drawLine (x, mid + 2.f, x, mid + h, 4.f); }
            else      { g.drawLine (x, mid + 2.f, x, mid + h, 4.f); }
            if (k == 1) g.fillEllipse (x - 3.4f, (both ? mid - h : mid + h) - 3.4f, 6.8f, 6.8f);
        }
        if (mode == 2)   /* DUAL: la derecha tiene su propio tiempo */
        {
            float lv2 = mix;
            for (int k = 1; k <= 20; ++k)
            {
                lv2 *= (k == 1 ? 1.f : fb);
                if (lv2 < 0.012f) break;
                const float tt = tR * (float) k; if (tt > T) break;
                const float h = 5.f + hMax * 0.85f * lv2, x = X (tt);
                g.setColour (c.withAlpha (juce::jlimit (0.25f, 1.f, 0.3f + 0.65f * lv2)));
                g.drawLine (x, mid + 2.f, x, mid + h, 4.f);
                if (k == 1) g.fillEllipse (x - 3.4f, mid + h - 3.4f, 6.8f, 6.8f);
            }
        }
    }
    /* leyenda */
    for (int u = 0; u < ac::kUnits; ++u)
    {
        const float lx = R - 232.f, ly = r.getY() + 10.f + (float) u * 15.f;
        g.setColour (ac::unitColour (u).withAlpha (proc.vb (ac::pid (u, "on")) ? 1.f : 0.3f));
        g.fillRoundedRectangle (lx, ly, 10.f, 10.f, 2.f);
        g.setColour (juce::Colour (0xffffcd8c).withAlpha (0.62f)); g.setFont (font (9.5f));
        const float ms = shown[u][0] * 1000.f;
        g.drawText (juce::String (ac::unitName (u)) + "  " + juce::String ((int) std::round (ms)) + " ms",
                    juce::Rectangle<float> (lx + 16.f, ly - 2.f, 200.f, 14.f), juce::Justification::centredLeft);
    }
}

/* ======================================================================= OutMeter */
OutMeter::OutMeter (ACDelayProcessor& p) : proc (p) { startTimerHz (30); }
void OutMeter::timerCallback()
{
    const float a = proc.peakL.load(), b = proc.peakR.load();
    if (std::fabs (a - pk[0]) > 0.002f || std::fabs (b - pk[1]) > 0.002f) { pk[0] = a; pk[1] = b; repaint(); }
}
void OutMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    lamp (g, juce::Rectangle<float> (r.getCentreX() - 11.f, r.getY(), 22.f, 22.f), pk[0] > 0.98f || pk[1] > 0.98f,
          juce::Colour (0xffe0351a));
    ledMeter (g, r.withTrimmedTop (30.f), pk);
}

/* ======================================================================= Editor */
ACDelayEditor::ACDelayEditor (ACDelayProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    /* ---- cabecera ---- */
    for (auto* b : { &bPrev, &bNext }) { b->setFontHeight (17.f); addAndMakeVisible (*b); }
    for (auto* b : { &bSave, &bTrash, &bDice }) { b->setFontHeight (14.f); addAndMakeVisible (*b); }
    bSave.setButtonText ("SAVE"); bTrash.setButtonText ("DEL"); bDice.setButtonText ("RND");
    bPower.setClickingTogglesState (true); bPower.setButtonText (""); addAndMakeVisible (bPower);
    presetBox.setTextWhenNothingSelected ("Default");
    addAndMakeVisible (presetBox);
    buildPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 1) return;
        auto files = presetDir().findChildFiles (juce::File::findFiles, false, "*.acdelay");
        files.sort();
        if (id - 2 < files.size()) loadPreset (files[id - 2]);
    };
    bPrev.onClick = [this] { const int n = presetBox.getNumItems(); if (n > 1) { int i = juce::jmax (1, presetBox.getSelectedItemIndex()); presetBox.setSelectedItemIndex ((i - 1 + n) % n); } };
    bNext.onClick = [this] { const int n = presetBox.getNumItems(); if (n > 1) { int i = juce::jmax (0, presetBox.getSelectedItemIndex()); presetBox.setSelectedItemIndex ((i + 1) % n); } };
    bSave.onClick  = [this] { savePresetDialog(); };
    bTrash.onClick = [this] { deleteCurrentPreset(); };
    bDice.onClick  = [this] { randomise(); };
    mButtons.push_back (std::make_unique<BA> (proc.apvts, ac::mid ("bypass"), bPower));

    /* ---- pestañas ---- */
    for (int u = 0; u < ac::kUnits; ++u)
    {
        tab[u] = std::make_unique<UnitTab> (u, proc);
        tab[u]->onClick = [this, u]
        {
            if (auto* q = proc.p (ac::mid ("tab")))
            { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) u)); q->endChangeGesture(); }
            bindUnit (u);
        };
        addAndMakeVisible (*tab[u]);
    }

    timeline = std::make_unique<Timeline> (proc);
    addAndMakeVisible (*timeline);

    /* ---- panel principal ---- */
    bTap.onClick = [this] { proc.tapTempo(); };
    addAndMakeVisible (bTap);
    bLofi.setClickingTogglesState (true); bLofi.setFontHeight (14.f); addAndMakeVisible (bLofi);

    kAnalog   = std::make_unique<KnobBox> ("ANALOG",   "OFF", "4",    col::amber());
    kDelay    = std::make_unique<KnobBox> ("DELAY",    "1/64T", "2 Bar", col::amber());
    kFeedback = std::make_unique<KnobBox> ("FEEDBACK", "0",   "200",  col::amber());
    kDry      = std::make_unique<KnobBox> ("DRY",      "0",   "100",  col::amber());
    kWet      = std::make_unique<KnobBox> ("WET",      "0",   "100",  col::amber());
    kOut      = std::make_unique<KnobBox> ("OUTPUT",   "-18", "+18",  col::amber());
    for (auto* k : { kAnalog.get(), kDelay.get(), kFeedback.get(), kDry.get(), kWet.get(), kOut.get() }) addAndMakeVisible (*k);

    for (auto* b : { &bInvL, &bInvR, &bPing, &bDual, &bMono })
    { b->setClickingTogglesState (false); b->setFontHeight (15.f); addAndMakeVisible (*b); }
    bInvL.setButtonText (juce::String::fromUTF8 ("\xc3\x98 L"));
    bInvR.setButtonText (juce::String::fromUTF8 ("\xc3\x98 R"));
    bPing.setButtonText ("PING PONG"); bDual.setButtonText ("DUAL"); bMono.setButtonText ("MONO");
    auto setMode = [this] (int m)
    {
        if (auto* q = proc.p (ac::pid (openTab, "mode")))
        { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) m)); q->endChangeGesture(); }
        refreshUnitUI();
    };
    bMono.onClick = [setMode] { setMode (0); };
    bPing.onClick = [setMode] { setMode (1); };
    bDual.onClick = [setMode] { setMode (2); };
    auto flip = [this] (const char* id)
    {
        if (auto* q = proc.p (ac::pid (openTab, id)))
        { const bool v = q->getValue() > 0.5f; q->beginChangeGesture(); q->setValueNotifyingHost (v ? 0.f : 1.f); q->endChangeGesture(); }
        refreshUnitUI();
    };
    bInvL.onClick = [flip] { flip ("invL"); };
    bInvR.onClick = [flip] { flip ("invR"); };

    for (auto* b : { &bBaseBpm, &bBaseHost, &bBaseMs })
    { b->setClickingTogglesState (false); b->setFontHeight (15.f); addAndMakeVisible (*b); }
    auto setBase = [this] (int m)
    {
        if (auto* q = proc.p (ac::mid ("tbase")))
        { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) m)); q->endChangeGesture(); }
        bindUnit (openTab);
    };
    bBaseBpm.onClick  = [setBase] { setBase (0); };
    bBaseHost.onClick = [setBase] { setBase (1); };
    bBaseMs.onClick   = [setBase] { setBase (2); };

    disp = std::make_unique<LedDisplay> (proc);
    disp->sideNum = [this] (int) { return juce::String ("1"); };
    disp->sideText = [this] (int which)
    {
        const int base = proc.vi (ac::mid ("tbase"));
        const bool dual = proc.vi (ac::pid (openTab, "mode")) == 2;
        const int side = (dual && which == 1) ? 1 : 0;
        if (base == 2) return juce::String ((int) std::round (proc.v (ac::pid (openTab, side ? "msR" : "msL")))) + " ms";
        const int d = proc.vi (ac::pid (openTab, side ? "divR" : "divL"));
        return juce::String (ac::divs()[(size_t) juce::jlimit (0, 16, d)].name);
    };
    addAndMakeVisible (*disp);

    meter = std::make_unique<OutMeter> (proc);
    addAndMakeVisible (*meter);

    /* ---- sub-paneles ---- */
    kModDepth = std::make_unique<KnobBox> ("DEPTH", "0", "100", juce::Colour (0xff6fd2e0), false, 12.f);
    kModRate  = std::make_unique<KnobBox> ("RATE",  "0.05", "12", juce::Colour (0xff6fd2e0), false, 12.f);
    kPanRate  = std::make_unique<KnobBox> ("RATE",  "0.05", "12", juce::Colour (0xff7a4a05), true, 12.f);
    kPanDepth = std::make_unique<KnobBox> ("DEPTH", "0", "100", juce::Colour (0xff7a4a05), true, 12.f);
    kHpf      = std::make_unique<KnobBox> ("HIPASS", "20Hz", "20k", juce::Colour (0xff6fd2e0), false, 12.f);
    kLpf      = std::make_unique<KnobBox> ("LOPASS", "20Hz", "20k", juce::Colour (0xff6fd2e0), false, 12.f);
    kSend     = std::make_unique<KnobBox> ("SEND",  "0", "100", juce::Colour (0xffffb08a), false, 12.f);
    kDuck     = std::make_unique<KnobBox> ("AMOUNT", "0", "100", juce::Colour (0xff8fe0d6), false, 12.f);
    kSize     = std::make_unique<KnobBox> ("SIZE",  "0", "100", juce::Colour (0xffffb08a), false, 12.f);
    for (auto* k : { kModDepth.get(), kModRate.get(), kPanRate.get(), kPanDepth.get(),
                     kHpf.get(), kLpf.get(), kSend.get(), kDuck.get(), kSize.get() })
    { k->setPlaqueStyle (false); addAndMakeVisible (*k); }

    bPanSync.setClickingTogglesState (true); bPanSync.setFontHeight (12.f); addAndMakeVisible (bPanSync);
    bPanOn.setClickingTogglesState (false);  bPanOn.setButtonText ("");  addAndMakeVisible (bPanOn);
    bLink.setClickingTogglesState (true); bLink.setButtonText ("LINK"); bLink.setFontHeight (11.f); addAndMakeVisible (bLink);
    for (auto* b : { &bWaveSin, &bWaveTri, &bWaveSqr })
    { b->setClickingTogglesState (false); b->setFontHeight (12.f); addAndMakeVisible (*b); }
    bWaveSin.kind = 0; bWaveTri.kind = 1; bWaveSqr.kind = 2;
    for (auto* b : { &bWaveSin, &bWaveTri, &bWaveSqr }) b->setButtonText ({});
    auto setWave = [this] (int w)
    {
        if (auto* q = proc.p (ac::pid (openTab, "pwave")))
        { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) w)); q->endChangeGesture(); }
        refreshUnitUI();
    };
    bWaveSin.onClick = [setWave] { setWave (0); };
    bWaveTri.onClick = [setWave] { setWave (1); };
    bWaveSqr.onClick = [setWave] { setWave (2); };
    panDiv.addItemList (ac::divNames(), 1); addAndMakeVisible (panDiv);

    for (auto* b : { &bRoom, &bPlate, &bHall })
    { b->setClickingTogglesState (false); b->setFontHeight (12.f); addAndMakeVisible (*b); }
    auto setSpace = [this] (int s)
    {
        if (auto* q = proc.p (ac::mid ("space")))
        { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) s)); q->endChangeGesture(); }
        refreshUnitUI();
    };
    bRoom.onClick  = [setSpace] { setSpace (0); };
    bPlate.onClick = [setSpace] { setSpace (1); };
    bHall.onClick  = [setSpace] { setSpace (2); };

    /* conexiones maestras */
    mSliders.push_back (std::make_unique<SA> (proc.apvts, ac::mid ("dry"),  kDry->slider));
    mSliders.push_back (std::make_unique<SA> (proc.apvts, ac::mid ("wet"),  kWet->slider));
    mSliders.push_back (std::make_unique<SA> (proc.apvts, ac::mid ("out"),  kOut->slider));
    mSliders.push_back (std::make_unique<SA> (proc.apvts, ac::mid ("size"), kSize->slider));

    lastBase = proc.vi (ac::mid ("tbase"));
    openTab = juce::jlimit (0, 2, proc.vi (ac::mid ("tab")));
    bindUnit (openTab);

    setResizable (true, true);
    setResizeLimits (kW * 7 / 10, kH * 7 / 10, kW * 15 / 10, kH * 15 / 10);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (kW, kH);
    startTimerHz (14);
}

ACDelayEditor::~ACDelayEditor() { setLookAndFeel (nullptr); }

/* -------------------------------------------------------------- bindUnit */
void ACDelayEditor::bindUnit (int u)
{
    openTab = juce::jlimit (0, 2, u);
    uSliders.clear(); uButtons.clear(); uCombos.clear();
    const int base = proc.vi (ac::mid ("tbase"));

    /* DELAY: en BPM/HOST mueve la division; en MS, los milisegundos */
    kDelay->slider.setRotaryParameters (juce::degreesToRadians (-228.f) + juce::MathConstants<float>::halfPi,
                                        juce::degreesToRadians (48.f) + juce::MathConstants<float>::halfPi, true);
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, base == 2 ? "msL" : "divL"), kDelay->slider));
    kDelay->setRange (base == 2 ? "1 ms" : "1/64T", base == 2 ? "2000" : "2 Bar");

    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "fb"),    kFeedback->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "analog"), kAnalog->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "mdep"),  kModDepth->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "mrate"), kModRate->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "pdep"),  kPanDepth->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "prate"), kPanRate->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "hpf"),   kHpf->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "lpf"),   kLpf->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "send"),  kSend->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, "duck"),  kDuck->slider));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, base == 2 ? "msL" : "divL"), disp->sideL));
    uSliders.push_back (std::make_unique<SA> (proc.apvts, ac::pid (openTab, base == 2 ? "msR" : "divR"), disp->sideR));

    uButtons.push_back (std::make_unique<BA> (proc.apvts, ac::pid (openTab, "lofi"),  bLofi));
    uButtons.push_back (std::make_unique<BA> (proc.apvts, ac::pid (openTab, "psync"), bPanSync));
    uButtons.push_back (std::make_unique<BA> (proc.apvts, ac::pid (openTab, "flink"), bLink));
    uCombos.push_back  (std::make_unique<CA> (proc.apvts, ac::pid (openTab, "pdiv"),  panDiv));

    for (int i = 0; i < ac::kUnits; ++i) tab[i]->setToggleState (i == openTab, juce::dontSendNotification);
    refreshUnitUI();
    repaint();
}

void ACDelayEditor::refreshUnitUI()
{
    const int mode = proc.vi (ac::pid (openTab, "mode"));
    bMono.setToggleState (mode == 0, juce::dontSendNotification);
    bPing.setToggleState (mode == 1, juce::dontSendNotification);
    bDual.setToggleState (mode == 2, juce::dontSendNotification);
    bInvL.setToggleState (proc.vb (ac::pid (openTab, "invL")), juce::dontSendNotification);
    bInvR.setToggleState (proc.vb (ac::pid (openTab, "invR")), juce::dontSendNotification);
    const int base = proc.vi (ac::mid ("tbase"));
    bBaseBpm.setToggleState  (base == 0, juce::dontSendNotification);
    bBaseHost.setToggleState (base == 1, juce::dontSendNotification);
    bBaseMs.setToggleState   (base == 2, juce::dontSendNotification);
    const int w = proc.vi (ac::pid (openTab, "pwave"));
    bWaveSin.setToggleState (w == 0, juce::dontSendNotification);
    bWaveTri.setToggleState (w == 1, juce::dontSendNotification);
    bWaveSqr.setToggleState (w == 2, juce::dontSendNotification);
    const int sp2 = proc.vi (ac::mid ("space"));
    bRoom.setToggleState  (sp2 == 0, juce::dontSendNotification);
    bPlate.setToggleState (sp2 == 1, juce::dontSendNotification);
    bHall.setToggleState  (sp2 == 2, juce::dontSendNotification);
    bPanOn.setToggleState (proc.v (ac::pid (openTab, "pdep")) > 0.5f, juce::dontSendNotification);

    disp->dualActive = (mode == 2);
    disp->sideR.setEnabled (mode == 2);
    const bool sync = proc.vb (ac::pid (openTab, "psync"));
    panDiv.setVisible (sync); kPanRate->setVisible (! sync);
    disp->repaint();
}

/* ----------------------------------------------------------------- timer */
void ACDelayEditor::timerCallback()
{
    /* si la base de tiempo o la pestaña cambian desde fuera (automatizacion, preset),
       hay que rehacer las conexiones: el mando DELAY pasa de divisiones a milisegundos */
    const int base = proc.vi (ac::mid ("tbase"));
    const int wantTab = juce::jlimit (0, 2, proc.vi (ac::mid ("tab")));
    if (base != lastBase || wantTab != openTab) { lastBase = base; bindUnit (wantTab); }

    for (int u = 0; u < ac::kUnits; ++u)
    {
        const juce::String m = juce::String ((int) std::round (proc.v (ac::pid (u, "mix")))) + "%";
        tab[u]->setMixText (m);
    }
    refreshUnitUI();
    disp->repaint();
    kDelay->setValueText ({});
}

/* ---------------------------------------------------------------- presets */
juce::File ACDelayEditor::presetDir() const
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                .getChildFile ("Donatello").getChildFile ("AC Delay").getChildFile ("Presets");
    if (! d.exists()) d.createDirectory();
    return d;
}
void ACDelayEditor::buildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addItem ("Default", 1);
    auto files = presetDir().findChildFiles (juce::File::findFiles, false, "*.acdelay");
    files.sort();
    int id = 2;
    for (auto& f : files) presetBox.addItem (f.getFileNameWithoutExtension(), id++);
    if (currentPreset.existsAsFile()) presetBox.setText (currentPreset.getFileNameWithoutExtension(), juce::dontSendNotification);
    else presetBox.setSelectedId (1, juce::dontSendNotification);
}
void ACDelayEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", currentPreset.existsAsFile() ? currentPreset.getFileNameWithoutExtension() : "Mi preset");
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        const juce::String name = w->getTextEditorContents ("name").trim();
        std::unique_ptr<juce::AlertWindow> own (w);
        if (r != 1 || name.isEmpty()) return;
        auto f = presetDir().getChildFile (juce::File::createLegalFileName (name) + ".acdelay");
        if (auto xml = proc.apvts.copyState().createXml()) xml->writeTo (f);
        currentPreset = f;
        buildPresetMenu();
    }), false);
}
void ACDelayEditor::loadPreset (const juce::File& f)
{
    if (! f.existsAsFile()) return;
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (proc.apvts.state.getType()))
        {
            proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentPreset = f;
            bindUnit (juce::jlimit (0, 2, proc.vi (ac::mid ("tab"))));
        }
}
void ACDelayEditor::deleteCurrentPreset()
{
    if (! currentPreset.existsAsFile()) return;
    const juce::String n = currentPreset.getFileNameWithoutExtension();
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::NoIcon, "Borrar preset",
        "Se borra \"" + n + "\". No se puede deshacer.", "Borrar", "Cancelar", nullptr,
        juce::ModalCallbackFunction::create ([this] (int r)
        {
            if (r != 1) return;
            currentPreset.deleteFile();
            currentPreset = juce::File();
            buildPresetMenu();
        }));
}
void ACDelayEditor::randomise()
{
    juce::Random r;
    auto set = [this] (const juce::String& id, float v)
    { if (auto* q = proc.p (id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); } };
    for (int u = 0; u < ac::kUnits; ++u)
    {
        set (ac::pid (u, "mode"),   (float) r.nextInt (3));
        set (ac::pid (u, "divL"),   (float) (4 + r.nextInt (10)));
        set (ac::pid (u, "divR"),   (float) (4 + r.nextInt (10)));
        set (ac::pid (u, "fb"),     20.f + r.nextFloat() * 55.f);
        set (ac::pid (u, "analog"), (float) r.nextInt (5));
        set (ac::pid (u, "mdep"),   r.nextFloat() * 40.f);
        set (ac::pid (u, "pdep"),   r.nextBool() ? 0.f : r.nextFloat() * 60.f);
        set (ac::pid (u, "send"),   r.nextFloat() * 45.f);
        set (ac::pid (u, "mix"),    10.f + r.nextFloat() * 30.f);
    }
    set (ac::mid ("space"), (float) r.nextInt (3));
    set (ac::mid ("size"),  25.f + r.nextFloat() * 55.f);
    refreshUnitUI();
}

/* ---------------------------------------------------------------- resized */
void ACDelayEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    auto S = [s] (int v) { return (int) std::round ((float) v * s); };
    auto R = [&] (int x, int y, int w, int h) { return juce::Rectangle<int> (S (x), S (y), S (w), S (h)); };

    rHeader = R (0, 0, kW, 100);
    rTabs   = R (14, 112, kW - 28, 56);
    rTl     = R (14, 178, kW - 28, 96);
    rCream  = R (12, 286, kW - 24, 348);
    rSubs   = R (12, 646, kW - 24, 188);

    /* cabecera */
    const int hy = rHeader.getCentreY();
    bPrev.setBounds  (S (640), hy - S (24), S (50), S (48));
    presetBox.setBounds (S (698), hy - S (24), S (254), S (48));
    bNext.setBounds  (S (960), hy - S (24), S (50), S (48));
    bSave.setBounds  (S (1032), hy - S (24), S (56), S (48));
    bTrash.setBounds (S (1094), hy - S (24), S (56), S (48));
    bDice.setBounds  (S (1156), hy - S (24), S (56), S (48));
    bPower.setBounds (getWidth() - S (74), hy - S (26), S (52), S (52));

    /* pestañas */
    const int tw = (rTabs.getWidth() - S (24)) / 3;
    for (int u = 0; u < ac::kUnits; ++u)
        tab[u]->setBounds (rTabs.getX() + u * (tw + S (12)), rTabs.getY(), tw, rTabs.getHeight());

    timeline->setBounds (rTl);

    /* ---------- panel crema ---------- */
    const int cx = rCream.getX(), cy = rCream.getY();
    bTap.setBounds  (cx + S (16), cy + S (16), S (148), S (112));
    bLofi.setBounds (cx + S (16), cy + S (136), S (148), S (34));
    kAnalog->setBounds (cx + S (12), cy + S (182), S (156), S (146));

    kDelay->setBounds (cx + S (178), cy + S (22), S (152), S (200));

    const int mx = cx + S (338), mw = S (400);
    const int gp = S (9);
    const int w1 = S (68), w2 = S (118), w3 = S (82);
    int bx = mx + (mw - (w1 * 2 + w2 + w3 + gp * 3)) / 2;
    bInvL.setBounds (bx, cy + S (14), w1, S (42)); bx += w1 + gp;
    bPing.setBounds (bx, cy + S (14), w2, S (42)); bx += w2 + gp;
    bDual.setBounds (bx, cy + S (14), w3, S (42)); bx += w3 + gp;
    bInvR.setBounds (bx, cy + S (14), w1, S (42));
    disp->setBounds (mx, cy + S (66), mw, S (150));
    const int bw = S (90);
    bBaseBpm.setBounds  (mx + mw / 2 - S (142), cy + S (228), bw, S (42));
    bBaseHost.setBounds (mx + mw / 2 - S (45),  cy + S (228), bw, S (42));
    bBaseMs.setBounds   (mx + mw / 2 + S (52),  cy + S (228), bw, S (42));

    kFeedback->setBounds (cx + S (746), cy + S (22), S (152), S (200));
    meter->setBounds     (cx + S (908), cy + S (20), S (54), S (290));

    const int rx = cx + S (978);
    kDry->setBounds (rx,           cy + S (40), S (106), S (136));
    kWet->setBounds (rx + S (120), cy + S (40), S (106), S (136));
    kOut->setBounds (rx + S (60),  cy + S (186), S (106), S (142));

    /* ---------- sub-paneles ---------- */
    const int n = 5;
    const float flex[n] = { 1.05f, 1.3f, 1.15f, 0.9f, 0.9f };
    float tot = 0; for (float f : flex) tot += f;
    int x = rSubs.getX();
    for (int i = 0; i < n; ++i)
    {
        const int w = (int) std::round ((rSubs.getWidth() - S (12) * (n - 1)) * (flex[i] / tot));
        sp[i] = juce::Rectangle<int> (x, rSubs.getY(), w, rSubs.getHeight());
        x += w + S (12);
    }
    auto twoKnobs = [&] (juce::Rectangle<int> p, KnobBox* a, KnobBox* b, int kw, int kh, int yoff)
    {
        const int gap = S (16);
        const int left = p.getCentreX() - (kw * 2 + gap) / 2;
        a->setBounds (left, p.getY() + yoff, kw, kh);
        b->setBounds (left + kw + gap, p.getY() + yoff, kw, kh);
    };
    const int kw = S (84), kh = S (116);
    twoKnobs (sp[0], kModDepth.get(), kModRate.get(), kw, kh, S (34));

    /* AUTO PAN */
    {
        const auto p = sp[1];
        const int gap = S (14);
        const int left = p.getCentreX() - (kw * 2 + gap) / 2;
        kPanRate->setBounds (left, p.getY() + S (32), kw, kh);
        kPanDepth->setBounds (left + kw + gap, p.getY() + S (32), kw, kh);
        panDiv.setBounds (left - S (3), p.getY() + S (32) + (kh - S (60)) / 2, kw + S (6), S (32));
        bPanSync.setBounds (p.getCentreX() - S (84), p.getBottom() - S (36), S (58), S (26));
        bPanOn.setBounds (p.getRight() - S (34), p.getY() + S (9), S (20), S (20));
        const int ww = S (34);
        bWaveSin.setBounds (p.getCentreX() - S (18),               p.getBottom() - S (36), ww, S (26));
        bWaveTri.setBounds (p.getCentreX() - S (18) + ww + S (5),  p.getBottom() - S (36), ww, S (26));
        bWaveSqr.setBounds (p.getCentreX() - S (18) + (ww + S (5)) * 2, p.getBottom() - S (36), ww, S (26));
    }
    /* FILTERS */
    {
        const auto p = sp[2];
        const int gap = S (40);
        const int left = p.getCentreX() - (kw * 2 + gap) / 2;
        kHpf->setBounds (left, p.getY() + S (34), kw, kh);
        kLpf->setBounds (left + kw + gap, p.getY() + S (34), kw, kh);
        bLink.setBounds (p.getCentreX() - S (17), p.getY() + S (74), S (34), S (26));
    }
    /* REVERB */
    {
        const auto p = sp[3];
        kSend->setBounds (p.getCentreX() - kw - S (9), p.getY() + S (32), kw, kh);
        kSize->setBounds (p.getCentreX() + S (9), p.getY() + S (32), kw, kh);
        const int bw2 = S (56);
        bRoom.setBounds  (p.getCentreX() - bw2 - bw2 / 2 - S (4), p.getBottom() - S (36), bw2, S (26));
        bPlate.setBounds (p.getCentreX() - bw2 / 2,               p.getBottom() - S (36), bw2, S (26));
        bHall.setBounds  (p.getCentreX() + bw2 / 2 + S (4),       p.getBottom() - S (36), bw2, S (26));
    }
    /* DUCKING */
    kDuck->setBounds (sp[4].getCentreX() - kw / 2, sp[4].getY() + S (40), kw, kh);
}

/* ------------------------------------------------------------------ paint */
void ACDelayEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / (float) kW;
    auto S = [s] (float v) { return v * s; };

    g.fillAll (juce::Colour (0xff0f0c08));
    headerPanel (g, rHeader.toFloat());

    /* logo */
    {
        const float lx = S (96), ly = (float) rHeader.getCentreY();
        g.setFont (font (S (46.f), true, true));
        const juce::String a = "AC ", b = "Delay";
        const float wa = g.getCurrentFont().getStringWidthFloat (a), wb = g.getCurrentFont().getStringWidthFloat (b);
        g.setColour (juce::Colour (0xff22384d));
        g.drawText (a + b, juce::Rectangle<float> (lx, ly - S (30.f) + S (3.f), wa + wb + S (20.f), S (50.f)), juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xfffbf5e6));
        g.drawText (a,  juce::Rectangle<float> (lx, ly - S (30.f), wa + S (10.f), S (50.f)), juce::Justification::centredLeft);
        g.drawText (b,  juce::Rectangle<float> (lx + wa, ly - S (30.f), wb + S (10.f), S (50.f)), juce::Justification::centredLeft);
        juce::Path sw;
        const float y0 = ly + S (19.f);
        sw.startNewSubPath (lx - S (2.f), y0 + S (3.f));
        sw.quadraticTo (lx + (wa + wb) * 0.5f, y0 - S (4.f), lx + wa + wb + S (14.f), y0 - S (1.f));
        sw.lineTo (lx + wa + wb + S (14.f), y0 + S (4.f));
        sw.quadraticTo (lx + (wa + wb) * 0.5f, y0 + S (2.f), lx - S (2.f), y0 + S (8.f));
        sw.closeSubPath();
        g.setColour (juce::Colour (0xffc8341e)); g.fillPath (sw);
    }
    /* menu hamburguesa */
    {
        const float hx = S (28.f), hy = (float) rHeader.getCentreY() - S (13.f);
        g.setColour (juce::Colour (0xffdfd3b6));
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (hx, hy + (float) i * S (10.f), S (40.f), S (6.f), 2.f);
    }
    /* separador vertical */
    g.setColour (juce::Colours::white.withAlpha (0.2f));
    g.fillRoundedRectangle (S (612.f), (float) rHeader.getCentreY() - S (26.f), S (3.f), S (52.f), 2.f);

    /* tornillos de la cabecera */
    screw (g, { S (14.f), S (14.f) }, S (16.f));
    screw (g, { (float) getWidth() - S (14.f), S (14.f) }, S (16.f));

    /* ---------- panel crema ---------- */
    creamPanel (g, rCream.toFloat(), S (9.f));
    for (auto c : { rCream.getTopLeft(), rCream.getTopRight(), rCream.getBottomLeft(), rCream.getBottomRight() })
        screw (g, juce::Point<float> ((float) c.x + (c.x == rCream.getX() ? S (11.f) : -S (11.f)),
                                      (float) c.y + (c.y == rCream.getY() ? S (11.f) : -S (11.f))), S (15.f));
    /* separador antes de la columna maestra */
    {
        const float x = (float) (rCream.getX()) + S (964.f);
        juce::ColourGradient gr (juce::Colours::transparentBlack, x, (float) rCream.getY() + S (14.f),
                                 juce::Colour (0xff5a4a2c).withAlpha (0.5f), x, (float) rCream.getCentreY(), false);
        gr.addColour (1.0, juce::Colours::transparentBlack);
        g.setGradientFill (gr); g.fillRect (x, (float) rCream.getY() + S (18.f), S (3.f), (float) rCream.getHeight() - S (36.f));
        spaced (g, "MASTER", juce::Rectangle<float> ((float) rCream.getX() + S (978.f), (float) rCream.getY() + S (14.f), S (226.f), S (16.f)),
                S (11.f), juce::Colour (0xff6d5c3a), S (3.f));
    }
    /* nota del TAP */
    {
        const auto r = bTap.getBounds().toFloat();
        g.setColour (juce::Colour (0xff5e3304));
        g.setFont (font (S (9.5f)));
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92 NEAREST BPM"),
                    r.withY (r.getBottom() - S (26.f)).withHeight (S (16.f)), juce::Justification::centred);
    }

    /* ---------- sub-paneles ---------- */
    struct SP { juce::Colour c; const char* title; bool dark; };
    const SP spec[5] = { { col::navy(),            "MODULATION", false },
                         { juce::Colour (0xffe9a420), "AUTO PAN", true  },
                         { col::navy(),            "FILTERS",    false },
                         { col::red(),             "REVERB",     false },
                         { col::teal(),            "DUCKING",    false } };
    for (int i = 0; i < 5; ++i)
    {
        colourPanel (g, sp[i].toFloat(), spec[i].c, S (9.f));
        screw (g, { (float) sp[i].getX() + S (12.f), (float) sp[i].getY() + S (12.f) }, S (12.f));
        screw (g, { (float) sp[i].getRight() - S (12.f), (float) sp[i].getY() + S (12.f) }, S (12.f));
        const juce::Rectangle<float> tr ((float) sp[i].getX(), (float) sp[i].getY() + S (10.f), (float) sp[i].getWidth(), S (20.f));
        if (! spec[i].dark)
        {
            spaced (g, spec[i].title, tr.translated (0, S (1.6f)), S (13.5f), juce::Colours::black.withAlpha (0.45f), S (1.3f), true, true);
            spaced (g, spec[i].title, tr, S (13.5f), juce::Colour (0xfff3e8cc), S (1.3f), true, true);
        }
        else spaced (g, spec[i].title, tr, S (13.5f), juce::Colour (0xff3a2503), S (1.3f), true, true);
    }

    if (panDiv.isVisible())
    {
        const auto pr = panDiv.getBounds().toFloat();
        spaced (g, "RATE", juce::Rectangle<float> (pr.getX(), pr.getBottom() + S (5.f), pr.getWidth(), S (16.f)),
                S (12.f), juce::Colour (0xff3a2503), S (0.9f), true, true);
    }
}
