/* AC DELAY — pintado vintage: panel crema, perillas de metal con aro moleteado,
   display LED ambar, botones biselados, tornillos y sub-paneles de colores. */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace vu {

/* ---------------------------------------------------------------- paleta */
namespace col {
inline juce::Colour cream()   { return juce::Colour (0xffe6d9b8); }
inline juce::Colour creamHi() { return juce::Colour (0xfff2e9d2); }
inline juce::Colour creamLo() { return juce::Colour (0xffd0bd91); }
inline juce::Colour ink()     { return juce::Colour (0xff2a2114); }
inline juce::Colour inkSoft() { return juce::Colour (0xff4e4229); }
inline juce::Colour amber()   { return juce::Colour (0xfff0901d); }
inline juce::Colour amberHi() { return juce::Colour (0xffffb43c); }
inline juce::Colour led()     { return juce::Colour (0xffff9b22); }
inline juce::Colour navy()    { return juce::Colour (0xff2f516e); }
inline juce::Colour navyHi()  { return juce::Colour (0xff4a7093); }
inline juce::Colour btnHi()   { return juce::Colour (0xff3c372e); }
inline juce::Colour btnLo()   { return juce::Colour (0xff211e19); }
inline juce::Colour plaque()  { return juce::Colour (0xffe8dcbe); }
inline juce::Colour red()     { return juce::Colour (0xffb23a24); }
inline juce::Colour teal()    { return juce::Colour (0xff2d6b6b); }
}

inline juce::Font font (float h, bool bold = true, bool italic = false)
{
    int st = (bold ? juce::Font::bold : juce::Font::plain) | (italic ? juce::Font::italic : 0);
    return juce::Font (juce::FontOptions ((float) h, st));
}

/* texto con separacion extra entre letras, como las serigrafias de los equipos viejos */
inline void spaced (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r,
                    float h, juce::Colour c, float gap = 1.6f, bool bold = true, bool italic = false)
{
    const juce::Font f = font (h, bold, italic);
    float w = 0;
    for (auto ch : s) w += f.getStringWidthFloat (juce::String::charToString (ch)) + gap;
    w -= gap;
    float x = r.getCentreX() - w * 0.5f;
    g.setColour (c); g.setFont (f);
    for (auto ch : s)
    {
        const juce::String one = juce::String::charToString (ch);
        g.drawText (one, juce::Rectangle<float> (x, r.getY(), 80.f, r.getHeight()), juce::Justification::centredLeft);
        x += f.getStringWidthFloat (one) + gap;
    }
}

/* ---------------------------------------------------------------- tornillo */
inline void screw (juce::Graphics& g, juce::Point<float> c, float d = 15.f)
{
    const juce::Rectangle<float> r (c.x - d * 0.5f, c.y - d * 0.5f, d, d);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (r.translated (0, 1.2f));
    juce::ColourGradient gr (juce::Colour (0xffefe6cf), r.getX() + d * 0.33f, r.getY() + d * 0.28f,
                             juce::Colour (0xff574d3b), r.getRight(), r.getBottom(), true);
    gr.addColour (0.5, juce::Colour (0xff9c9079));
    g.setGradientFill (gr); g.fillEllipse (r);
    g.setColour (juce::Colour (0xff3a3327));
    const float t = juce::jmax (1.6f, d * 0.14f);
    g.fillRoundedRectangle (r.getX() + d * 0.17f, c.y - t * 0.5f, d * 0.66f, t, 1.f);
    g.fillRoundedRectangle (c.x - t * 0.5f, r.getY() + d * 0.17f, t, d * 0.66f, 1.f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawEllipse (r.reduced (0.6f), 0.9f);
}

/* ---------------------------------------------------------------- paneles */
inline void creamPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 9.f)
{
    juce::ColourGradient gr (juce::Colour (0xffece0c2), r.getX(), r.getY(),
                             juce::Colour (0xffd2bf93), r.getRight() * 0.35f, r.getBottom(), false);
    gr.addColour (0.42, juce::Colour (0xffe2d3ae));
    g.setGradientFill (gr); g.fillRoundedRectangle (r, corner);
    /* brillo de arriba a la izquierda, como papel satinado */
    juce::ColourGradient hi (juce::Colours::white.withAlpha (0.34f), r.getX() + r.getWidth() * 0.18f, r.getY(),
                             juce::Colours::transparentWhite, r.getCentreX(), r.getCentreY(), true);
    g.setGradientFill (hi); g.fillRoundedRectangle (r, corner);
    /* tramado de semitono muy suave */
    g.setColour (juce::Colour (0xff6b5a36).withAlpha (0.055f));
    for (float y = r.getY() + 3; y < r.getBottom(); y += 6)
        for (float x = r.getX() + 3; x < r.getRight(); x += 6)
            g.fillEllipse (x, y, 1.1f, 1.1f);
    g.setColour (juce::Colour (0xff8a7850)); g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.f);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawLine (r.getX() + corner, r.getY() + 1.2f, r.getRight() - corner, r.getY() + 1.2f, 1.4f);
}

inline void colourPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, float corner = 9.f)
{
    juce::ColourGradient gr (base.brighter (0.26f), r.getX(), r.getY(), base.darker (0.34f), r.getX(), r.getBottom(), false);
    gr.addColour (0.32, base);
    g.setGradientFill (gr); g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.drawLine (r.getX() + corner, r.getY() + 1.4f, r.getRight() - corner, r.getY() + 1.4f, 1.6f);
    juce::ColourGradient sh (juce::Colours::transparentBlack, r.getX(), r.getBottom() - 22.f,
                             juce::Colours::black.withAlpha (0.26f), r.getX(), r.getBottom(), false);
    g.setGradientFill (sh); g.fillRoundedRectangle (r, corner);
}

/* cabecera azul gastada con tramado */
inline void headerPanel (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::ColourGradient gr (juce::Colour (0xff4a7093), r.getX(), r.getY(),
                             juce::Colour (0xff1b3047), r.getX(), r.getBottom(), false);
    gr.addColour (0.36, juce::Colour (0xff355574));
    gr.addColour (0.74, juce::Colour (0xff243f58));
    g.setGradientFill (gr); g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (float x = r.getX(); x < r.getRight(); x += 5) g.fillRect (x, r.getY(), 2.f, r.getHeight());
    /* el tramado se desvanece hacia la derecha */
    for (float y = r.getY() + 3; y < r.getBottom(); y += 7)
        for (float x = r.getX() + 3; x < r.getRight(); x += 7)
        {
            const float f = 1.f - juce::jlimit (0.f, 1.f, (x - r.getX()) / (r.getWidth() * 0.46f));
            if (f <= 0.01f) break;
            g.setColour (juce::Colours::white.withAlpha (0.13f * f));
            g.fillEllipse (x, y, 1.2f, 1.2f);
        }
    juce::ColourGradient sh (juce::Colours::transparentBlack, r.getX(), r.getBottom() - 16.f,
                             juce::Colours::black.withAlpha (0.42f), r.getX(), r.getBottom(), false);
    g.setGradientFill (sh); g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.16f)); g.fillRect (r.getX(), r.getY(), r.getWidth(), 3.f);
    g.setColour (juce::Colour (0xff11202f)); g.fillRect (r.getX(), r.getBottom() - 4.f, r.getWidth(), 4.f);
}

/* hueco oscuro y hundido: display, medidor, linea de tiempo */
inline void recess (juce::Graphics& g, juce::Rectangle<float> r, float corner = 9.f)
{
    juce::ColourGradient gr (juce::Colour (0xff120c05), r.getX(), r.getY(),
                             juce::Colour (0xff1c1308), r.getX(), r.getBottom(), false);
    g.setGradientFill (gr); g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colour (0xff272118)); g.drawRoundedRectangle (r.reduced (1.f), corner, 2.4f);
    juce::ColourGradient in (juce::Colours::black.withAlpha (0.8f), r.getX(), r.getY(),
                             juce::Colours::transparentBlack, r.getX(), r.getY() + 18.f, false);
    g.setGradientFill (in); g.fillRoundedRectangle (r, corner);
    juce::ColourGradient gl (juce::Colours::white.withAlpha (0.1f), r.getX(), r.getY(),
                             juce::Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.3f, false);
    g.setGradientFill (gl); g.fillRoundedRectangle (r.reduced (2.f), corner - 1.f);
}

/* placa negra con el nombre, como las chapitas atornilladas de los equipos */
inline void plaque (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& txt,
                    float h = 13.f, bool dots = true)
{
    juce::ColourGradient gr (juce::Colour (0xff3a362e), r.getX(), r.getY(),
                             juce::Colour (0xff201d17), r.getX(), r.getBottom(), false);
    g.setGradientFill (gr); g.fillRoundedRectangle (r, 5.f);
    g.setColour (juce::Colour (0xff0d0b08)); g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
    g.setColour (juce::Colours::white.withAlpha (0.17f));
    g.drawLine (r.getX() + 5, r.getY() + 1.2f, r.getRight() - 5, r.getY() + 1.2f, 1.2f);
    spaced (g, txt, r.withTrimmedTop (1.f), h, col::plaque(), 1.1f, true, true);
    if (dots && r.getWidth() > 70.f)
    {
        g.setColour (juce::Colour (0xff7d705a));
        g.fillEllipse (r.getX() + 6.f, r.getCentreY() - 2.f, 4.f, 4.f);
        g.fillEllipse (r.getRight() - 10.f, r.getCentreY() - 2.f, 4.f, 4.f);
    }
}

/* ------------------------------------------------------------- la perilla */
inline void drawKnob (juce::Graphics& g, juce::Rectangle<float> area, double prop01,
                      juce::Colour arcColour, bool showArc = true)
{
    const float d  = juce::jmin (area.getWidth(), area.getHeight());
    const juce::Point<float> c (area.getCentreX(), area.getCentreY());
    const float rBody = d * 0.345f, rArc = d * 0.425f, rTick = d * 0.472f;
    const float a0 = juce::degreesToRadians (-228.f), sweep = juce::degreesToRadians (276.f);
    const float ang = a0 + sweep * (float) juce::jlimit (0.0, 1.0, prop01);
    auto pol = [&] (float a, float r) { return juce::Point<float> (c.x + r * std::cos (a), c.y + r * std::sin (a)); };

    /* marcas alrededor */
    g.setColour (juce::Colour (0xff4a3d26));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + sweep * (float) i / 10.f;
        const auto p0 = pol (a, rTick), p1 = pol (a, rTick + d * 0.055f);
        g.drawLine (p0.x, p0.y, p1.x, p1.y, d * 0.022f);
    }
    /* arco: pista y valor */
    if (showArc)
    {
        juce::Path tr; tr.addCentredArc (c.x, c.y, rArc, rArc, 0.f, a0, a0 + sweep, true);
        g.setColour (juce::Colour (0xff5a4c32).withAlpha (0.5f));
        g.strokePath (tr, juce::PathStrokeType (d * 0.052f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (prop01 > 0.004)
        {
            juce::Path va; va.addCentredArc (c.x, c.y, rArc, rArc, 0.f, a0, ang, true);
            g.setColour (arcColour);
            g.strokePath (va, juce::PathStrokeType (d * 0.052f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    /* sombra proyectada */
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - rBody, c.y - rBody + d * 0.035f, rBody * 2, rBody * 2);
    /* cuerpo negro */
    juce::ColourGradient bg (juce::Colour (0xff4b443a), c.x - rBody * 0.4f, c.y - rBody * 0.55f,
                             juce::Colour (0xff0d0b08), c.x + rBody, c.y + rBody, true);
    bg.addColour (0.55, juce::Colour (0xff26221c));
    g.setGradientFill (bg); g.fillEllipse (c.x - rBody, c.y - rBody, rBody * 2, rBody * 2);
    /* moleteado */
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    for (int i = 0; i < 72; ++i)
    {
        const float a = juce::degreesToRadians ((float) i * 5.f);
        const auto p0 = pol (a, rBody * 0.9f), p1 = pol (a, rBody);
        g.drawLine (p0.x, p0.y, p1.x, p1.y, d * 0.011f);
    }
    /* tapa de metal cepillado */
    const float rc = rBody * 0.80f;
    juce::ColourGradient mg (juce::Colour (0xfffbf6e8), c.x - rc * 0.6f, c.y - rc * 0.9f,
                             juce::Colour (0xff8d8674), c.x + rc * 0.7f, c.y + rc * 0.9f, false);
    mg.addColour (0.26, juce::Colour (0xffddd5c2));
    mg.addColour (0.50, juce::Colour (0xffb3ab98));
    mg.addColour (0.74, juce::Colour (0xffe2dac7));
    g.setGradientFill (mg); g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
    juce::ColourGradient gl (juce::Colours::white.withAlpha (0.62f), c.x - rc * 0.3f, c.y - rc * 0.5f,
                             juce::Colours::transparentWhite, c.x, c.y + rc * 0.2f, true);
    g.setGradientFill (gl); g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
    g.setColour (juce::Colours::black.withAlpha (0.38f)); g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1.f);
    /* aguja naranja */
    const auto tip = pol (ang, rBody * 0.80f), base = pol (ang, rBody * 0.17f);
    g.setColour (juce::Colours::black.withAlpha (0.32f));
    g.drawLine (base.x, base.y + d * 0.014f, tip.x, tip.y + d * 0.014f, d * 0.062f);
    g.setColour (juce::Colour (0xffe8701a));
    g.drawLine (base.x, base.y, tip.x, tip.y, d * 0.050f);
}

/* ---------------------------------------------------------------- Look */
class VintageLook : public juce::LookAndFeel_V4
{
public:
    VintageLook()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff201d17));
        setColour (juce::PopupMenu::textColourId, col::plaque());
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::amber().withAlpha (0.8f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff2b1703));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff201d17));
        setColour (juce::ComboBox::textColourId, col::plaque());
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff0d0b08));
        setColour (juce::ComboBox::arrowColourId, col::amber());
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff201d17));
        setColour (juce::TooltipWindow::textColourId, col::plaque());
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float, float, juce::Slider& s) override
    {
        auto acc = s.findColour (juce::Slider::rotarySliderFillColourId, true);
        if (acc == juce::Colour()) acc = col::amber();
        drawKnob (g, juce::Rectangle<int> (x, y, w, h).toFloat(), (double) pos, acc);
    }
    juce::Font getPopupMenuFont() override { return font (14.f, false); }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (15.f, (float) b.getHeight() * 0.52f)); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override
    { l.setBounds (7, 0, b.getWidth() - 22, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setJustificationType (juce::Justification::centred); }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        const juce::Rectangle<float> r (0, 0, (float) w, (float) h);
        juce::ColourGradient gr (juce::Colour (0xff2b2721), 0, 0, juce::Colour (0xff191711), 0, (float) h, false);
        g.setGradientFill (gr); g.fillRoundedRectangle (r, 5.f);
        g.setColour (juce::Colour (0xff0d0b08)); g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
        g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawLine (5.f, 1.2f, (float) w - 5.f, 1.2f, 1.2f);
        g.setColour (col::amber().withAlpha (0.8f));
        juce::Path p; p.addTriangle ((float) w - 15, (float) h * 0.42f, (float) w - 7, (float) h * 0.42f, (float) w - 11, (float) h * 0.62f);
        g.fillPath (p);
    }
};

/* --------------------------------------------------------- boton biselado */
class VButton : public juce::Button
{
public:
    explicit VButton (const juce::String& t = {}) : juce::Button (t) { setButtonText (t); }
    void setFontHeight (float h) { fh = h; repaint(); }
    void setItalicText (bool i) { ital = i; repaint(); }
    void paintButton (juce::Graphics& g, bool hover, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();
        if (on)
        {
            juce::ColourGradient gr (juce::Colour (0xffffb53f), 0, r.getY(), juce::Colour (0xffb25a06), 0, r.getBottom(), false);
            gr.addColour (0.55, juce::Colour (0xffe27c11));
            g.setGradientFill (gr); g.fillRoundedRectangle (r, 7.f);
            g.setColour (juce::Colour (0xff7a4305)); g.drawRoundedRectangle (r, 7.f, 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawLine (r.getX() + 7, r.getY() + 1.6f, r.getRight() - 7, r.getY() + 1.6f, 1.8f);
            g.setColour (col::amberHi().withAlpha (0.28f)); g.drawRoundedRectangle (r.expanded (1.6f), 8.f, 2.4f);
        }
        else
        {
            juce::ColourGradient gr (col::btnHi(), 0, r.getY(), col::btnLo(), 0, r.getBottom(), false);
            g.setGradientFill (gr); g.fillRoundedRectangle (r, 7.f);
            g.setColour (juce::Colour (0xff0d0b08)); g.drawRoundedRectangle (r, 7.f, 1.f);
            g.setColour (juce::Colours::white.withAlpha (0.17f)); g.drawLine (r.getX() + 7, r.getY() + 1.4f, r.getRight() - 7, r.getY() + 1.4f, 1.4f);
            juce::ColourGradient sh (juce::Colours::transparentBlack, 0, r.getBottom() - 10, juce::Colours::black.withAlpha (0.4f), 0, r.getBottom(), false);
            g.setGradientFill (sh); g.fillRoundedRectangle (r, 7.f);
        }
        if (hover && ! down) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, 7.f); }
        if (down)            { g.setColour (juce::Colours::black.withAlpha (0.18f)); g.fillRoundedRectangle (r, 7.f); }
        const float h = fh > 0 ? fh : juce::jmin (15.f, (float) getHeight() * 0.42f);
        spaced (g, getButtonText(), r, h, on ? juce::Colour (0xff2b1703) : col::plaque(), 0.9f, true, ital);
    }
private:
    float fh = 0; bool ital = false;
};

/* ------------------------------------------------------------------ LED */
inline void lamp (juce::Graphics& g, juce::Rectangle<float> r, bool on, juce::Colour c = juce::Colour (0xffff8e14))
{
    if (on)
    {
        g.setColour (c.withAlpha (0.45f)); g.fillEllipse (r.expanded (r.getWidth() * 0.55f));
        juce::ColourGradient gr (c.brighter (0.9f), r.getX() + r.getWidth() * 0.34f, r.getY() + r.getHeight() * 0.3f,
                                 c.darker (0.6f), r.getRight(), r.getBottom(), true);
        g.setGradientFill (gr); g.fillEllipse (r);
    }
    else
    {
        g.setColour (juce::Colour (0xff241f17)); g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawEllipse (r.reduced (0.5f), 1.f);
    }
}

/* --------------------------------------------------- medidor de escalera */
inline void ledMeter (juce::Graphics& g, juce::Rectangle<float> r, float pk[2], int segs = 22)
{
    recess (g, r, 8.f);
    const auto in = r.reduced (7.f, 6.f);
    const float colW = (in.getWidth() - 4.f) * 0.5f;
    const float segH = (in.getHeight() - (segs - 1) * 2.4f) / (float) segs;
    for (int c = 0; c < 2; ++c)
    {
        const float db = juce::Decibels::gainToDecibels (juce::jmax (1.0e-6f, pk[c]));
        const float norm = juce::jlimit (0.f, 1.f, (db + 48.f) / 48.f);
        const int lit = (int) std::round (norm * segs);
        for (int i = 0; i < segs; ++i)
        {
            const float y = in.getBottom() - (i + 1) * segH - i * 2.4f;
            const juce::Rectangle<float> s (in.getX() + c * (colW + 4.f), y, colW, segH);
            if (i < lit)
            {
                const juce::Colour cc = i >= segs - 3 ? juce::Colour (0xffff4a22)
                                      : i >= segs - 7 ? juce::Colour (0xffffb21e)
                                                      : juce::Colour (0xff4fd93f);
                g.setColour (cc.withAlpha (0.35f)); g.fillRoundedRectangle (s.expanded (1.6f), 2.f);
                g.setColour (cc); g.fillRoundedRectangle (s, 1.6f);
                g.setColour (juce::Colours::white.withAlpha (0.3f)); g.drawLine (s.getX() + 1, s.getY() + 0.7f, s.getRight() - 1, s.getY() + 0.7f, 0.9f);
            }
            else { g.setColour (juce::Colour (0xff241d13)); g.fillRoundedRectangle (s, 1.6f); }
        }
    }
}

/* ---------------------------------------------------- texto de LED ambar */
inline void ledText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r,
                     float h, juce::Justification j = juce::Justification::centred, float glow = 1.f)
{
    const juce::Font f = font (h, true, true);
    g.setFont (f);
    if (glow > 0.f)
    {
        g.setColour (col::led().withAlpha (0.20f * glow));
        for (int i = 1; i <= 3; ++i) g.drawText (s, r.expanded ((float) i * 0.9f), j);
    }
    g.setColour (col::led()); g.drawText (s, r, j);
}

} // namespace vu
