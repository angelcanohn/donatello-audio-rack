// Estética DONATELLO: fondo oscuro, bordes redondeados, iluminación de color, knobs modernos
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui {

inline juce::Colour bg() { return juce::Colour (0xff0d0e11); }
inline juce::Colour panel() { return juce::Colour (0xff15171c); }
inline juce::Colour text() { return juce::Colour (0xfff2f2f5); }
inline juce::Colour dim() { return juce::Colour (0xff8e8e96); }

inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

// texto con espaciado entre letras (subtítulos tipo "FET / OPTO")
inline void spacedText (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h, float spacing, juce::Colour c, bool bold = false)
{
    juce::GlyphArrangement ga; ga.addLineOfText (font (h, bold), s, 0, 0);
    float w = 0; for (int i = 0; i < ga.getNumGlyphs(); ++i) w += ga.getGlyph (i).getBounds().getWidth();
    w = ga.getBoundingBox (0, -1, true).getWidth() + spacing * (float) (s.length() - 1);
    float x = r.getCentreX() - w / 2; g.setColour (c); g.setFont (font (h, bold));
    for (auto ch : s) { const juce::String one = juce::String::charToString (ch); g.drawText (one, juce::Rectangle<float> (x, r.getY(), 60, r.getHeight()), juce::Justification::centredLeft); x += font (h, bold).getStringWidthFloat (one) + spacing; }
}

// brillo: trazos sucesivos con alfa decreciente
inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w, float glow = 10)
{
    for (int i = 4; i >= 1; --i) { g.setColour (c.withAlpha (0.06f * (5 - i))); g.strokePath (p, juce::PathStrokeType (w + glow * i / 4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// tarjeta de módulo con borde iluminado
inline void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on, bool hot = false)
{
    const float rad = 16;
    juce::ColourGradient gr (c.withMultipliedBrightness (0.22f).withMultipliedSaturation (on ? 0.9f : 0.2f), r.getCentreX(), r.getY(), juce::Colour (0xff101114), r.getCentreX(), r.getBottom(), false);
    g.setGradientFill (gr); g.fillRoundedRectangle (r, rad);
    juce::Path p; p.addRoundedRectangle (r.reduced (1), rad);
    const juce::Colour e = on ? c : c.withSaturation (0.1f).withBrightness (0.35f);
    for (int i = 3; i >= 1; --i) { g.setColour (e.withAlpha ((on ? 0.10f : 0.03f) * (4 - i) * (hot ? 1.6f : 1))); g.strokePath (p, juce::PathStrokeType (1.5f + 3.f * (float) i)); }
    g.setColour (e.withAlpha (on ? 0.95f : 0.5f)); g.strokePath (p, juce::PathStrokeType (1.6f));
}

// icono de encendido
inline void drawPower (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on)
{
    const auto col = on ? c : dim().withAlpha (0.6f); const float s = std::min (r.getWidth(), r.getHeight()) * 0.42f; const auto ctr = r.getCentre();
    juce::Path p; p.addCentredArc (ctr.x, ctr.y, s, s, 0, juce::MathConstants<float>::pi * 0.22f, juce::MathConstants<float>::pi * 1.78f, true);
    p.startNewSubPath (ctr.x, ctr.y - s * 1.15f); p.lineTo (ctr.x, ctr.y - s * 0.1f);
    if (on) glowStroke (g, p, col, 2.4f, 6); else { g.setColour (col); g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff17191e)); setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a3d45));
        setColour (juce::ComboBox::textColourId, text()); setColour (juce::ComboBox::arrowColourId, text());
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b1d22)); setColour (juce::PopupMenu::textColourId, text());
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2c2f36)); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17191e)); setColour (juce::TextButton::textColourOffId, text());
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1b1d22)); setColour (juce::AlertWindow::textColourId, text());
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff101114)); setColour (juce::TextEditor::textColourId, text()); setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a3d45));
    }

    // knob: aro de color iluminado + disco oscuro + indicador + valor en el centro
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto col = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("col", (juce::int64) 0xff22c55e));
        const bool bip = s.getProperties()["bip"]; const bool showVal = s.getProperties().getWithDefault ("showValue", true);
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6); const float d = std::min (r.getWidth(), r.getHeight()); r = r.withSizeKeepingCentre (d, d);
        const float tw = juce::jmax (3.f, d * 0.065f), rad = d / 2 - tw; const auto c = r.getCentre(); const float ang = a0 + pos * (a1 - a0), mid = (a0 + a1) / 2;
        juce::Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
        g.setColour (juce::Colour (0xff2a2c32)); g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float from = bip ? mid : a0;
        if (std::abs (ang - from) > 0.01f) { juce::Path v; v.addCentredArc (c.x, c.y, rad, rad, 0, std::min (from, ang), std::max (from, ang), true); glowStroke (g, v, s.isEnabled() ? col : dim(), tw, d * 0.09f); }
        const float ir = rad - tw * 1.6f;
        const bool red = s.getProperties()["red"];
        juce::ColourGradient disc (red ? juce::Colour (0xffe0423a) : juce::Colour (0xff3a3c42), c.x - ir * 0.3f, c.y - ir * 0.6f, red ? juce::Colour (0xff5c0b0b) : juce::Colour (0xff121316), c.x + ir * 0.4f, c.y + ir, true);
        g.setGradientFill (disc); g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2, 1.2f);
        juce::Path ptr; const float p0 = ir * (showVal ? 0.72f : 0.25f), p1 = ir * 0.95f;
        ptr.startNewSubPath (c.x + p0 * std::sin (ang), c.y - p0 * std::cos (ang)); ptr.lineTo (c.x + p1 * std::sin (ang), c.y - p1 * std::cos (ang));
        g.setColour (juce::Colours::white.withAlpha (0.92f)); g.strokePath (ptr, juce::PathStrokeType (juce::jmax (2.f, d * 0.022f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (showVal) { g.setColour (text()); g.setFont (font (juce::jmax (11.f, d * 0.17f), true)); g.drawText (s.getTextFromValue (s.getValue()), r.withSizeKeepingCentre (d * 0.8f, d * 0.3f), juce::Justification::centred); }
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f); g.setColour (b.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 7);
        g.setColour (b.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 7, 1);
        juce::Path a; const float ax = (float) w - 14, ay = (float) h / 2; a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
        g.setColour (text()); g.strokePath (a, juce::PathStrokeType (1.6f));
    }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (17.f, (float) b.getHeight() * 0.48f), true); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (8, 0, b.getWidth() - 26, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setJustificationType (juce::Justification::centredLeft); }
    juce::Font getPopupMenuFont() override { return font (14); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (16.f, (float) h * 0.45f), true); }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgc, bool hl, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool on = b.getToggleState();
        const auto c = b.getProperties().contains ("col") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["col"]) : juce::Colour (0xff3a3d45);
        g.setColour (on ? b.findColour (juce::TextButton::buttonOnColourId) : bgc.brighter (hl ? 0.08f : 0).darker (down ? 0.1f : 0)); g.fillRoundedRectangle (r, 8);
        g.setColour (b.getProperties().contains ("col") ? c : juce::Colour (0xff3a3d45)); g.drawRoundedRectangle (r, 8, b.getProperties().contains ("col") ? 1.6f : 1.f);
    }
};

} // namespace ui
