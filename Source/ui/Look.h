// Estética DONATELLO: fondo oscuro, bordes redondeados, iluminación de color, knobs modernos
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <map>

namespace ui {

inline juce::Colour bg() { return juce::Colour (0xff111215); }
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
    float x = r.getWidth() <= 0 ? r.getX() : r.getCentreX() - w / 2; g.setColour (c); g.setFont (font (h, bold));
    for (auto ch : s) { const juce::String one = juce::String::charToString (ch); g.drawText (one, juce::Rectangle<float> (x, r.getY(), 60, r.getHeight()), juce::Justification::centredLeft); x += font (h, bold).getStringWidthFloat (one) + spacing; }
}

// brillo: trazos sucesivos con alfa decreciente
inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w, float glow = 10)
{
    for (int i = 4; i >= 1; --i) { g.setColour (c.withAlpha (0.06f * (5 - i))); g.strokePath (p, juce::PathStrokeType (w + glow * i / 4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// tarjeta de módulo: grafito translúcido con borde fino (o panel de cobre cepillado para el PREAMP 1073)
// skin global de la interfaz (0 clásico · 1 kawaii · 2 rock · 3 épico · 4 medieval rock): tiñe el fondo y el borde de las tarjetas
inline int& uiSkin() { static int s = 0; return s; }
inline const char* skinName (int sk) { return sk == 1 ? "kawaii" : sk == 2 ? "rock" : sk == 3 ? "epic" : sk == 4 ? "medieval" : ""; }
// arte de los skins (stickers y textura de tarjeta), cargado una vez desde BinaryData
inline juce::Image skinArt (const juce::String& resource)
{
    static std::map<juce::String, juce::Image> cache;
    auto it = cache.find (resource); if (it != cache.end()) return it->second;
    int sz = 0; const auto* d = BinaryData::getNamedResource (resource.toRawUTF8(), sz);
    auto im = d ? juce::ImageCache::getFromMemory (d, sz) : juce::Image(); cache[resource] = im; return im;
}
inline juce::Image sticker (int sk, const char* name) { return skinArt (juce::String ("stk_") + skinName (sk) + "_" + name + "_png"); }
// título de módulo con la letra de cada skin
inline void skinTitle (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float h)
{
    const int sk = uiSkin();
    if (sk == 0) { g.setColour (text()); g.setFont (font (h)); g.drawFittedText (s, r.toNearestInt(), juce::Justification::centred, 1, 0.6f); return; }
    // letra de sistema del skin solo si existe en este equipo (si no, la normal)
    static const juce::StringArray installed = juce::Font::findAllTypefaceNames();
    const char* want = sk == 1 ? "Arial Rounded MT Bold" : sk == 2 ? "Marker Felt" : "Baskerville";
    juce::Font f = installed.contains (want) ? juce::Font (juce::FontOptions (want, h * (sk == 1 ? 1.05f : 1.15f), juce::Font::bold)) : font (h * 1.05f, true);
    if (sk == 2) f = f.italicised();
    float fw = juce::GlyphArrangement::getStringWidth (f, s); if (fw > r.getWidth() * 0.98f) { f = f.withHeight (f.getHeight() * r.getWidth() * 0.98f / fw); fw = juce::GlyphArrangement::getStringWidth (f, s); }
    juce::GlyphArrangement ga; ga.addLineOfText (f, s, r.getCentreX() - fw / 2, r.getCentreY() + f.getAscent() * 0.38f);
    juce::Path p; ga.createPath (p);
    if (sk == 2)   // brochazo rojo detrás
    { juce::Path b; const float y = r.getCentreY() + f.getAscent() * 0.32f, x0 = r.getCentreX() - fw / 2 - 6, x1 = r.getCentreX() + fw / 2 + 4;
      b.startNewSubPath (x0, y); b.quadraticTo ((x0 + x1) / 2, y - 3, x1, y + 2); g.setColour (juce::Colour (0xffd8231c)); g.strokePath (b, juce::PathStrokeType (5.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
    g.setColour (juce::Colours::black.withAlpha ((sk == 3 || sk == 4) ? 0.65f : 0.85f)); g.strokePath (p, juce::PathStrokeType (sk == 1 ? 4.f : 3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (sk == 3 || sk == 4) { juce::ColourGradient gg (juce::Colour (sk == 4 ? 0xfff5d89e : 0xfff3e0b0), 0, r.getY(), juce::Colour (sk == 4 ? 0xffc97a32 : 0xffb98a4a), 0, r.getBottom(), false); g.setGradientFill (gg); }
    else g.setColour (juce::Colours::white);
    g.fillPath (p);
}
// sombra de la tarjeta: la misma que DropShadow (máscara del rectángulo redondeado + desenfoque de caja, radio 22),
// pero la máscara desenfocada se calcula UNA vez por tamaño y se reutiliza (antes se recalculaba en cada repintado
// de cada medidor: era ~3/4 del trabajo de la interfaz). Mismo resultado píxel a píxel.
inline void cardShadow (juce::Graphics& g, juce::Rectangle<float> r, float rad)
{
    constexpr int radius = 16; const juce::Point<float> frac (r.getX() - std::floor (r.getX()), r.getY() - std::floor (r.getY()));
    struct Entry { juce::Image img; juce::Point<int> pos; };
    static std::map<juce::String, Entry> cache;
    const auto key = juce::String (r.getWidth(), 2) + "x" + juce::String (r.getHeight(), 2) + "@" + juce::String (frac.x, 3) + "," + juce::String (frac.y, 3) + "/" + juce::String (rad, 1);
    auto it = cache.find (key);
    if (it == cache.end())
    {
        if (cache.size() > 64) cache.clear();
        juce::Path sh; sh.addRoundedRectangle (juce::Rectangle<float> (frac.x, frac.y + 5, r.getWidth(), r.getHeight()), rad);
        const auto area = sh.getBounds().getSmallestIntegerContainer().expanded (radius + 1);
        juce::Image pathImage { juce::Image::SingleChannel, area.getWidth(), area.getHeight(), true };
        { juce::Graphics g2 (pathImage); g2.setColour (juce::Colours::white); g2.fillPath (sh, juce::AffineTransform::translation ((float) -area.getX(), (float) -area.getY())); }
        juce::Image blurred; juce::ImageEffects::applySingleChannelBoxBlurEffect (radius, pathImage, blurred);
        it = cache.emplace (key, Entry { blurred, area.getPosition() }).first;
    }
    // Sombra amplia difusa (sin recorte) + sombra de contacto ajustada al borde redondeado
    g.setColour (juce::Colours::black.withAlpha (0.62f));
    g.drawImageAt (it->second.img, (int) std::floor (r.getX()) + it->second.pos.x, (int) std::floor (r.getY()) + it->second.pos.y, true);
    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.drawRoundedRectangle (r.expanded (1.f).translated (0.f, 1.5f), rad + 1.f, 2.5f);
}
inline void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on, bool hot = false, int skin = 0)
{
    const float rad = 14;
    // La sombra difusa completa se dibuja en RackRoot::paint (detrás de cada tarjeta, sin recortes de componente)
    g.setColour (juce::Colours::black.withAlpha (0.34f));
    g.drawRoundedRectangle (r.expanded (0.8f).translated (0.f, 1.f), rad + 0.8f, 1.8f);
    if (skin == 1)
    {
        juce::ColourGradient cu (juce::Colour (0xff9a4a32), r.getX(), r.getY(), juce::Colour (0xff4b1d12), r.getRight(), r.getBottom(), false);
        cu.addColour (0.45, juce::Colour (0xff7a3523)); g.setGradientFill (cu); g.fillRoundedRectangle (r, rad);
        juce::Random rnd (11); g.saveState(); g.reduceClipRegion (r.toNearestInt());
        for (float y = r.getY(); y < r.getBottom(); y += 1.5f) { g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.025f + 0.03f * rnd.nextFloat())); g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); }
        g.restoreState();
        for (auto p : { r.getTopLeft().translated (12, 12), r.getTopRight().translated (-12, 12), r.getBottomLeft().translated (12, -12), r.getBottomRight().translated (-12, -12) })
        { juce::ColourGradient sc (juce::Colour (0xffd8c3a8), p.x - 2, p.y - 2, juce::Colour (0xff4a3a2a), p.x + 3, p.y + 3, true); g.setGradientFill (sc); g.fillEllipse (p.x - 4.5f, p.y - 4.5f, 9, 9); g.setColour (juce::Colour (0xff2a1d14)); g.drawLine (p.x - 3, p.y + 2, p.x + 3, p.y - 2, 1.2f); }
        g.setColour (juce::Colour (0xffe8a184).withAlpha (hot ? 0.9f : 0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, hot ? 2.f : 1.2f);
        if (! on) { g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r, rad); }
        return;
    }
    const int sk = juce::jlimit (0, 3, uiSkin());
    const juce::Colour top[4]  = { juce::Colour (0xff171c25), juce::Colour (0xff352059), juce::Colour (0xff2b1223), juce::Colour (0xff2f2216) },
                       mid[4]  = { juce::Colour (0xff0e1118), juce::Colour (0xff21143b), juce::Colour (0xff190b15), juce::Colour (0xff1b130c) },
                       bot[4]  = { juce::Colour (0xff090b10), juce::Colour (0xff140c26), juce::Colour (0xff0e060c), juce::Colour (0xff100b07) },
                       edge[4] = { juce::Colours::white,      juce::Colour (0xffff74cb), juce::Colour (0xffff2e7a), juce::Colour (0xffe2aa58) };
    juce::ColourGradient gr (top[sk], r.getCentreX(), r.getY(), bot[sk], r.getCentreX(), r.getBottom(), false);
    gr.addColour (0.38, mid[sk]);
    g.setGradientFill (gr); g.fillRoundedRectangle (r, rad);
    if (sk >= 1 && sk <= 3) if (auto tex = skinArt (juce::String ("tex_") + skinName (sk) + "_jpg"); tex.isValid())
    { juce::FillType ft (tex, juce::AffineTransform::translation (r.getX(), r.getY())); ft.setOpacity (sk == 1 ? 0.16f : 0.24f); g.setFillType (ft); g.fillRoundedRectangle (r, rad); }

    // Iluminación de cristal retroiluminado (empatada a la referencia Classic y a los tonos neón de Kawaii/Rock/Epic)
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r, rad); g.reduceClipRegion (clip);
        const auto accentCol = (sk == 0) ? c : (sk == 1 ? edge[1].interpolatedWith (c, 0.35f) : sk == 2 ? edge[2].interpolatedWith (c, 0.35f) : edge[3].interpolatedWith (c, 0.25f));
        const auto hiCol = on ? accentCol.interpolatedWith (juce::Colours::white, 0.58f) : juce::Colours::white;
        if (on)
        {
            // Halo radial vivo en la zona superior
            juce::ColourGradient bloom (accentCol.withAlpha (sk == 0 ? 0.44f : 0.32f), r.getCentreX(), r.getY() - 10.f,
                                        accentCol.withAlpha (0.0f), r.getCentreX(), r.getY() + r.getHeight() * 0.40f, true);
            bloom.addColour (0.42, accentCol.withAlpha (sk == 0 ? 0.17f : 0.12f));
            g.setGradientFill (bloom); g.fillRect (r.withHeight (r.getHeight() * 0.44f));

            // Foco intenso alrededor del botón de encendido arriba a la izquierda
            juce::ColourGradient pGlow (c.withAlpha (0.42f), r.getX() + 26.f, r.getY() + 24.f,
                                        c.withAlpha (0.0f), r.getX() + 126.f, r.getY() + 124.f, true);
            pGlow.addColour (0.40, c.withAlpha (0.14f));
            g.setGradientFill (pGlow); g.fillRect (r.withHeight (140.f));

            // Suave baño ambiental en el borde inferior (cristal flotante como la referencia)
            juce::ColourGradient botWash (accentCol.withAlpha (sk == 0 ? 0.16f : 0.12f), r.getCentreX(), r.getBottom() + 6.f,
                                          accentCol.withAlpha (0.0f), r.getCentreX(), r.getBottom() - 46.f, true);
            g.setGradientFill (botWash); g.fillRect (r.withTop (r.getBottom() - 50.f));
        }

        // Filo especular superior brillante (vidrio biselado iluminado)
        juce::ColourGradient topSpec (hiCol.withAlpha (0.0f), r.getX() + 6.f, r.getY() + 1.f,
                                      hiCol.withAlpha (0.0f), r.getRight() - 6.f, r.getY() + 1.f, false);
        topSpec.addColour (0.15, hiCol.withAlpha (on ? 0.68f : 0.12f));
        topSpec.addColour (0.50, hiCol.withAlpha (on ? 0.90f : 0.16f));
        topSpec.addColour (0.85, hiCol.withAlpha (on ? 0.68f : 0.12f));
        g.setGradientFill (topSpec);
        g.fillRect (r.getX() + rad * 0.32f, r.getY() + 0.4f, r.getWidth() - rad * 0.64f, 1.7f);

        // Detalles sutiles de esquina tech-neón para Kawaii (matching marco neón sakura)
        if (sk == 1)
        {
            g.setColour (edge[1].interpolatedWith (juce::Colours::white, 0.55f).withAlpha (on ? 0.72f : 0.25f));
            const float L = 12.f;
            g.drawLine (r.getX() + 4, r.getY() + 4, r.getX() + 4 + L, r.getY() + 4, 1.6f);
            g.drawLine (r.getRight() - 4 - L, r.getY() + 4, r.getRight() - 4, r.getY() + 4, 1.6f);
            g.drawLine (r.getX() + 4, r.getBottom() - 4, r.getX() + 4 + L, r.getBottom() - 4, 1.6f);
            g.drawLine (r.getRight() - 4 - L, r.getBottom() - 4, r.getRight() - 4, r.getBottom() - 4, 1.6f);
        }
    }

    // Borde perimetral de cristal iluminado (igual a la referencia en Classic, y empatado a cada skin en Kawaii/Rock/Epic)
    if (hot)
    {
        const auto hCol = sk == 0 ? c : edge[sk];
        g.setColour (hCol.withAlpha (0.95f));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.9f);
        juce::Path p; p.addRoundedRectangle (r, rad);
        for (int i = 1; i <= 3; ++i) { g.setColour (hCol.withAlpha (0.09f)); g.strokePath (p, juce::PathStrokeType (2.f + 3.f * (float) i)); }
    }
    else if (sk == 0 && on)
    {
        juce::ColourGradient bGrad (c.interpolatedWith (juce::Colours::white, 0.52f).withAlpha (0.86f), r.getCentreX(), r.getY(),
                                    c.interpolatedWith (juce::Colours::white, 0.28f).withAlpha (0.72f), r.getCentreX(), r.getBottom(), false);
        bGrad.addColour (0.45, c.withAlpha (0.48f));
        g.setGradientFill (bGrad);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.35f);
    }
    else if (sk == 2 && on)
    {
        // Rock: degradado eléctrico carmesí -> violeta cómic
        juce::ColourGradient bGrad (edge[2].interpolatedWith (juce::Colours::white, 0.25f).withAlpha (0.82f), r.getCentreX(), r.getY(),
                                    juce::Colour (0xffa83cff).withAlpha (0.68f), r.getCentreX(), r.getBottom(), false);
        g.setGradientFill (bGrad);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.45f);
    }
    else
    {
        juce::ColourGradient bGrad (edge[sk].interpolatedWith (juce::Colours::white, 0.30f).withAlpha (sk ? 0.72f : 0.16f),
                                    r.getCentreX(), r.getY(),
                                    edge[sk].withAlpha (sk ? 0.45f : 0.12f),
                                    r.getCentreX(), r.getBottom(), false);
        bGrad.addColour (0.48, edge[sk].withAlpha (sk ? 0.34f : 0.12f));
        g.setGradientFill (bGrad);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, sk ? 1.45f : 1.15f);
    }
    if (! on) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, rad); }
}

// icono de encendido con halo LED + núcleo blanco brillante
inline void drawPower (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on)
{
    const auto col = on ? c : dim().withAlpha (0.6f); const float s = std::min (r.getWidth(), r.getHeight()) * 0.42f; const auto ctr = r.getCentre();
    juce::Path p; p.addCentredArc (ctr.x, ctr.y, s, s, 0, juce::MathConstants<float>::pi * 0.22f, juce::MathConstants<float>::pi * 1.78f, true);
    p.startNewSubPath (ctr.x, ctr.y - s * 1.15f); p.lineTo (ctr.x, ctr.y - s * 0.1f);
    if (on)
    {
        glowStroke (g, p, col, 2.5f, 11);
        g.setColour (col.interpolatedWith (juce::Colours::white, 0.72f));
        g.strokePath (p, juce::PathStrokeType (1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff23262c)); setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3b3f47));
        setColour (juce::ComboBox::textColourId, text()); setColour (juce::ComboBox::arrowColourId, text());
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b1d22)); setColour (juce::PopupMenu::textColourId, text());
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2c2f36)); setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17191e)); setColour (juce::TextButton::textColourOffId, text());
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1b1d22)); setColour (juce::AlertWindow::textColourId, text());
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff101114)); setColour (juce::TextEditor::textColourId, text()); setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a3d45));
    }

    // knob: aro de color fino con brillo suave, cuerpo metálico oscuro, indicador blanco y valor en el centro
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        if (const int hw = s.getProperties()["hw"]; hw > 0) { drawHardwareKnob (g, x, y, w, h, pos, a0, a1, s, hw); return; }
        const auto col = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("col", (juce::int64) 0xff3ddbb4));
        const bool bip = s.getProperties()["bip"]; const bool showVal = s.getProperties().getWithDefault ("showValue", true); const bool red = s.getProperties()["red"];
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5); const float d = std::min (r.getWidth(), r.getHeight()); r = r.withSizeKeepingCentre (d, d);
        const float tw = juce::jmax (2.5f, d * 0.05f), rad = d / 2 - tw; const auto c = r.getCentre(); const float ang = a0 + pos * (a1 - a0), mid = (a0 + a1) / 2;
        if (! red)
        {
            juce::Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true);
            g.setColour (juce::Colour (0xff34373e)); g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float from = bip ? mid : a0;
            if (std::abs (ang - from) > 0.01f) { juce::Path v; v.addCentredArc (c.x, c.y, rad, rad, 0, std::min (from, ang), std::max (from, ang), true); glowStroke (g, v, s.isEnabled() ? col.withMultipliedSaturation (0.85f) : dim(), tw, d * 0.05f); }
        }
        const float ir = red ? rad * 0.98f : rad - tw * 1.5f;
        { juce::Path sh; sh.addEllipse (c.x - ir, c.y - ir + d * 0.03f, ir * 2, ir * 2); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), (int) (d * 0.08f), {}).drawForPath (g, sh); }
        if (red)
        {
            juce::ColourGradient ring (juce::Colour (0xff6a6d73), c.x, c.y - ir, juce::Colour (0xff1c1d21), c.x, c.y + ir, false); g.setGradientFill (ring); g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
            const float kr = ir * 0.78f; juce::ColourGradient body (juce::Colour (0xffe0735a), c.x - kr * 0.35f, c.y - kr * 0.55f, juce::Colour (0xff7a2414), c.x + kr * 0.4f, c.y + kr, true);
            g.setGradientFill (body); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
        }
        else
        {
            juce::ColourGradient body (juce::Colour (0xff45484f), c.x - ir * 0.35f, c.y - ir * 0.7f, juce::Colour (0xff131418), c.x + ir * 0.35f, c.y + ir, true);
            g.setGradientFill (body); g.fillEllipse (c.x - ir, c.y - ir, ir * 2, ir * 2);
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawEllipse (c.x - ir + 0.5f, c.y - ir + 0.5f, ir * 2 - 1, ir * 2 - 1, 1.f);
        }
        juce::Path ptr; const float p0 = ir * (showVal ? 0.74f : 0.3f), p1 = ir * 0.94f;
        ptr.startNewSubPath (c.x + p0 * std::sin (ang), c.y - p0 * std::cos (ang)); ptr.lineTo (c.x + p1 * std::sin (ang), c.y - p1 * std::cos (ang));
        g.setColour (juce::Colours::white.withAlpha (0.95f)); g.strokePath (ptr, juce::PathStrokeType (juce::jmax (1.8f, d * 0.018f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (showVal) { g.setColour (text()); g.setFont (font (juce::jmax (11.f, d * 0.15f))); g.drawText (s.getTextFromValue (s.getValue()), r.withSizeKeepingCentre (d * 0.8f, d * 0.3f), juce::Justification::centred); }
    }

    // knob de equipo real (ventanas avanzadas): marcas grabadas en el panel alrededor y perilla metálica
    //  hw 1: panel oscuro → perilla plateada con faldón · hw 2: panel plateado → perilla negra con línea blanca
    void drawHardwareKnob (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s, int hw)
    {
        const auto col = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("col", (juce::int64) 0xff3ddbb4));
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2); const float d = std::min (r.getWidth(), r.getHeight()); r = r.withSizeKeepingCentre (d, d);
        const auto c = r.getCentre(); const float rad = d / 2, ang = a0 + pos * (a1 - a0); const bool dark = hw == 1;
        if (hw >= 3)
        {   // estilos de equipo clásico (la escala con números la dibuja la ventana)
            const float kr = rad * (hw == 5 ? 0.62f : 0.7f);
            { juce::Path sh; sh.addEllipse (c.x - kr, c.y - kr + d * 0.06f, kr * 2, kr * 2); juce::DropShadow (juce::Colours::black.withAlpha (0.55f), (int) (d * 0.12f), { 2, 3 }).drawForPath (g, sh); }
            if (hw == 4)
            {   // perilla con faldón cromado (FET): aro negro estriado + faldón de metal + tapa cromada
                const float sr = rad * 0.9f; juce::ColourGradient sk (juce::Colour (0xffe6e7ea), c.x - sr, c.y - sr, juce::Colour (0xff6f7279), c.x + sr, c.y + sr, false);
                g.setGradientFill (sk); g.fillEllipse (c.x - sr, c.y - sr, sr * 2, sr * 2); g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawEllipse (c.x - sr, c.y - sr, sr * 2, sr * 2, 1.f);
                g.setColour (juce::Colour (0xff141416)); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
                for (int k = 0; k < 28; ++k) { const float a = (float) k * juce::MathConstants<float>::twoPi / 28; g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawLine (c.x + kr * 0.82f * std::sin (a), c.y - kr * 0.82f * std::cos (a), c.x + kr * std::sin (a), c.y - kr * std::cos (a), 1.f); }
                const float cr = kr * 0.62f; juce::ColourGradient cap (juce::Colours::white, c.x - cr * 0.5f, c.y - cr * 0.6f, juce::Colour (0xff7d8088), c.x + cr * 0.6f, c.y + cr, true); g.setGradientFill (cap); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
                g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawLine (c.x + sr * 0.72f * std::sin (ang), c.y - sr * 0.72f * std::cos (ang), c.x + sr * 0.98f * std::sin (ang), c.y - sr * 0.98f * std::cos (ang), juce::jmax (2.f, d * 0.03f));   // marca en el faldón
                return;
            }
            // 3: perilla «cabeza de gallina» (OPTO) · 5: selector de pala (RATIO)
            juce::Path body; body.addEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
            juce::Path tip; const float tl = hw == 5 ? rad * 1.0f : rad * 0.98f, tw = kr * (hw == 5 ? 0.42f : 0.5f);
            tip.startNewSubPath (-tw, 0); tip.lineTo (-tw * 0.55f, -tl); tip.quadraticTo (0, -tl - tw * 0.25f, tw * 0.55f, -tl); tip.lineTo (tw, 0); tip.closeSubPath();
            tip.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y)); body.addPath (tip);
            if (hw == 5) { juce::Path tail; tail.addRoundedRectangle (-tw * 0.8f, 0, tw * 1.6f, kr * 1.15f, tw * 0.5f); tail.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y)); body.addPath (tail); }
            { juce::DropShadow (juce::Colours::black.withAlpha (0.5f), (int) (d * 0.08f), { 2, 3 }).drawForPath (g, body); }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d3e43), c.x - kr, c.y - kr, juce::Colour (0xff070708), c.x + kr, c.y + kr, false)); g.fillPath (body);
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.strokePath (body, juce::PathStrokeType (1.f));
            if (hw == 5) { const float rr = kr * 0.18f; g.setColour (juce::Colour (0xffb9bcc2)); g.fillEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2); }   // tornillo central
            g.setColour (juce::Colours::white.withAlpha (0.95f)); g.drawLine (c.x + kr * 0.25f * std::sin (ang), c.y - kr * 0.25f * std::cos (ang), c.x + tl * 0.95f * std::sin (ang), c.y - tl * 0.95f * std::cos (ang), juce::jmax (2.f, d * 0.03f));
            return;
        }
        // marcas de la escala (grabadas)
        const auto tick = dark ? juce::Colours::white.withAlpha (0.55f) : juce::Colour (0xff1a1a1c).withAlpha (0.7f);
        for (int k = 0; k <= 10; ++k) { const float a = a0 + (a1 - a0) * (float) k / 10, r0 = rad * 0.86f, r1 = rad * (k % 5 == 0 ? 1.0f : 0.95f);
            g.setColour (tick); g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), k % 5 == 0 ? 1.4f : 1.f); }
        // arco de valor fino (color del módulo) por fuera de la perilla
        { juce::Path v; const float rv = rad * 0.8f; v.addCentredArc (c.x, c.y, rv, rv, 0, a0, ang, true); g.setColour (col.withAlpha (s.isEnabled() ? 0.9f : 0.3f)); g.strokePath (v, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        const float kr = rad * 0.68f;
        { juce::Path sh; sh.addEllipse (c.x - kr, c.y - kr + d * 0.05f, kr * 2, kr * 2); juce::DropShadow (juce::Colours::black.withAlpha (dark ? 0.8f : 0.5f), (int) (d * 0.1f), {}).drawForPath (g, sh); }
        if (dark)
        {   // faldón plateado + tapa cepillada
            juce::ColourGradient sk (juce::Colour (0xffd9dbe0), c.x - kr, c.y - kr, juce::Colour (0xff5d6067), c.x + kr, c.y + kr, false); g.setGradientFill (sk); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
            const float cr = kr * 0.72f; juce::ColourGradient cap (juce::Colour (0xfff4f5f7), c.x - cr * 0.4f, c.y - cr * 0.6f, juce::Colour (0xff8d9097), c.x + cr * 0.5f, c.y + cr, true); g.setGradientFill (cap); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 0.8f);
            for (int k = 0; k < 36; ++k) { const float a = (float) k * juce::MathConstants<float>::twoPi / 36; g.setColour (juce::Colours::black.withAlpha (0.08f)); g.drawLine (c.x + cr * std::sin (a), c.y - cr * std::cos (a), c.x + kr * std::sin (a), c.y - kr * std::cos (a), 0.8f); }   // estrías del faldón
            juce::Path p; p.startNewSubPath (c.x + kr * 0.15f * std::sin (ang), c.y - kr * 0.15f * std::cos (ang)); p.lineTo (c.x + kr * 0.98f * std::sin (ang), c.y - kr * 0.98f * std::cos (ang));
            g.setColour (juce::Colour (0xff111214)); g.strokePath (p, juce::PathStrokeType (juce::jmax (2.f, d * 0.035f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {   // perilla negra de baquelita
            juce::ColourGradient b (juce::Colour (0xff4a4c52), c.x - kr * 0.4f, c.y - kr * 0.7f, juce::Colour (0xff0b0b0d), c.x + kr * 0.4f, c.y + kr, true); g.setGradientFill (b); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
            g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawEllipse (c.x - kr + 0.5f, c.y - kr + 0.5f, kr * 2 - 1, kr * 2 - 1, 1.f);
            juce::Path p; p.startNewSubPath (c.x + kr * 0.3f * std::sin (ang), c.y - kr * 0.3f * std::cos (ang)); p.lineTo (c.x + kr * 0.95f * std::sin (ang), c.y - kr * 0.95f * std::cos (ang));
            g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (juce::jmax (2.f, d * 0.035f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // fader horizontal OUT GAIN: línea fina, puntos de escala y tirador con línea blanca
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle st, juce::Slider& s) override
    {
        if (st == juce::Slider::LinearVertical)   // fader de consola (supresor de ruido)
        {
            const float cx = (float) x + (float) w * 0.5f; const auto acc = s.findColour (juce::Slider::trackColourId);
            g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (cx - 4, (float) y, 8, (float) h, 4);
            g.setColour (acc.withAlpha (0.85f)); g.fillRoundedRectangle (cx - 2, pos, 4, (float) (y + h) - pos, 2);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); for (int k = 0; k <= 10; ++k) { const float yy = (float) y + (float) h * (float) k / 10; g.drawHorizontalLine ((int) yy, cx - 22, cx - 12); g.drawHorizontalLine ((int) yy, cx + 12, cx + 22); }
            const float ty = juce::jlimit ((float) y + 14, (float) (y + h) - 14, pos);
            juce::ColourGradient tb (juce::Colour (0xff5a5e66), cx, ty - 14, juce::Colour (0xff17181b), cx, ty + 14, false); g.setGradientFill (tb); g.fillRoundedRectangle (cx - 20, ty - 14, 40, 28, 4);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (cx - 20, ty - 14, 40, 28, 4, 1);
            g.setColour (juce::Colours::white.withAlpha (0.95f)); g.fillRect (cx - 16, ty - 0.75f, 32.f, 1.5f);
            return;
        }
        if (st != juce::Slider::LinearHorizontal) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, st, s); return; }
        if (s.getProperties()["big"])   // OUT GAIN de cada módulo: fader grande con escala y marca de 0 dB
        {
            const float cy = (float) y + (float) h * 0.5f, x0 = (float) x, x1 = (float) (x + w);   // pos ya viene dentro de [x, x+w]
            const auto acc = s.findColour (juce::Slider::trackColourId);
            g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle (x0 - 4, cy - 4.f, x1 - x0 + 8, 8, 4.f);
            g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (x0 - 4, cy - 4.f, x1 - x0 + 8, 8, 4.f, 1);
            const float z = (float) s.valueToProportionOfLength (0.0), zx = x0 + (x1 - x0) * z, tx = juce::jlimit (x0, x1, pos);
            g.setColour (acc.withAlpha (0.8f)); g.fillRoundedRectangle (juce::jmin (zx, tx), cy - 2.f, std::abs (tx - zx), 4, 2.f);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); for (int k = 0; k <= 12; ++k) { const float xx = x0 + (x1 - x0) * (float) k / 12; g.fillRect (xx - 0.5f, cy + 7.f, 1.f, 4.f); }
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.fillRect (zx - 0.75f, cy + 6.f, 1.5f, 7.f);
            juce::ColourGradient tb (juce::Colour (0xff50545c), tx, cy - 13, juce::Colour (0xff141518), tx, cy + 13, false); g.setGradientFill (tb); g.fillRoundedRectangle (tx - 10, cy - 13, 20, 26, 5);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (tx - 10, cy - 13, 20, 26, 5, 1);
            g.setColour (juce::Colours::white.withAlpha (0.95f)); g.fillRect (tx - 1.f, cy - 10.f, 2.f, 20.f);
            return;
        }
        const float cy = (float) y + (float) h * 0.42f;
        g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle ((float) x, cy - 2.5f, (float) w, 5, 2.5f);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle ((float) x, cy - 2.5f, (float) w, 5, 2.5f, 1);
        g.setColour (juce::Colours::white.withAlpha (0.28f)); for (int k = 0; k <= 16; ++k) g.fillEllipse ((float) x + (float) w * (float) k / 16 - 1, cy + 9, 2, 2);
        const float tx = juce::jlimit ((float) x + 5, (float) (x + w) - 5, pos);
        juce::ColourGradient tb (juce::Colour (0xff3d4047), tx, cy - 11, juce::Colour (0xff141518), tx, cy + 11, false); g.setGradientFill (tb); g.fillRoundedRectangle (tx - 6, cy - 11, 12, 22, 3);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (tx - 6, cy - 11, 12, 22, 3, 1);
        g.setColour (juce::Colours::white.withAlpha (0.95f)); g.fillRect (tx - 0.75f, cy - 8.f, 1.5f, 16.f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f); g.setColour (b.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 7);
        g.setColour (b.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 7, 1);
        juce::Path a; const float ax = (float) w - 14, ay = (float) h / 2; a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2); a.lineTo (ax + 4, ay - 2);
        g.setColour (text()); g.strokePath (a, juce::PathStrokeType (1.6f));
    }
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (juce::jmin (17.f, (float) b.getHeight() * 0.46f)); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (8, 0, b.getWidth() - 26, b.getHeight()); l.setFont (getComboBoxFont (b)); l.setJustificationType (juce::Justification::centredLeft); }
    juce::Font getPopupMenuFont() override { return font (14); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (16.f, (float) h * 0.45f)); }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool hl, bool down) override
    {
        if (const int hw = b.getProperties()["hw"]; hw > 0)
        { g.setColour (hw == 1 ? juce::Colours::white.withAlpha (b.getToggleState() ? 0.95f : 0.65f) : juce::Colour (0xff17181b).withAlpha (b.getToggleState() ? 0.95f : 0.7f));
          g.setFont (font (juce::jmin (11.5f, (float) b.getHeight() * 0.42f), true)); g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (20).withTrimmedRight (4), juce::Justification::centred); return; }
        LookAndFeel_V4::drawButtonText (g, b, hl, down);
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bgc, bool hl, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f); const bool on = b.getToggleState();
        if (const int hw = b.getProperties()["hw"]; hw > 0)
        {   // botón de equipo: metálico con piloto que se enciende
            const auto c = juce::Colour ((juce::uint32) (juce::int64) b.getProperties().getWithDefault ("col", (juce::int64) 0xff3ddbb4));
            juce::ColourGradient m (hw == 1 ? juce::Colour (0xff3b3e45) : juce::Colour (0xfff0f1f3), 0, r.getY(), hw == 1 ? juce::Colour (0xff15161a) : juce::Colour (0xffa9acb2), 0, r.getBottom(), false);
            g.setGradientFill (m); g.fillRoundedRectangle (r, 5); if (down) { g.setColour (juce::Colours::black.withAlpha (0.15f)); g.fillRoundedRectangle (r, 5); }
            g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawRoundedRectangle (r, 5, 1.f); g.setColour (juce::Colours::white.withAlpha (hl ? 0.35f : 0.18f)); g.drawLine (r.getX() + 5, r.getY() + 1.2f, r.getRight() - 5, r.getY() + 1.2f, 1.f);
            const float lr = 4.f, lx = r.getX() + 11, ly = r.getCentreY();
            if (on) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (lx - lr * 2.2f, ly - lr * 2.2f, lr * 4.4f, lr * 4.4f); }
            g.setColour (on ? c.brighter (0.4f) : juce::Colour (0xff2a2b2f)); g.fillEllipse (lx - lr, ly - lr, lr * 2, lr * 2); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (lx - lr, ly - lr, lr * 2, lr * 2, 0.8f);
            return;
        }
        const auto c = b.getProperties().contains ("col") ? juce::Colour ((juce::uint32) (juce::int64) b.getProperties()["col"]) : juce::Colour (0xff3a3d45);
        g.setColour (on ? b.findColour (juce::TextButton::buttonOnColourId) : bgc.brighter (hl ? 0.08f : 0).darker (down ? 0.1f : 0)); g.fillRoundedRectangle (r, 8);
        g.setColour (b.getProperties().contains ("col") ? c : juce::Colour (0xff3a3d45)); g.drawRoundedRectangle (r, 8, b.getProperties().contains ("col") ? 1.6f : 1.f);
    }
};

} // namespace ui
