// Ventanas AVANZADAS a pantalla completa (se abren con el botón AVANZADO de cada tarjeta)
//  · TRIPLE SPACE: estilo Pro-R — curva de tiempo de decaimiento por frecuencia (arrastrable) + EQ posterior
//  · ECHOLOGY: estilo H-Delay — línea de tiempo de los ecos (arrastrar el primer eco = tiempo libre) + controles por motor
//  · DUAL COMP: FET (input, ratio, attack, release) + OPTO (peak reduction, limit, emphasis) con historial de reducción
//  · SILK: umbral, rango, ancho de banda, tiempos y banda completa, con la curva de la banda que se atenúa
// Todo son parámetros del plugin (automatizables). Los valores por defecto suenan exactamente como antes.
#pragma once
#include "Cards.h"

namespace ui {

class AdvWin : public juce::Component, private juce::Timer
{
public:
    AdvWin (DonatelloRackProcessor& p, Type t, int instance, juce::String ttl, std::function<void()> close)
        : proc (p), T (t), inst (instance), title (std::move (ttl)), col (juce::Colour (info (t).colour)), onClose (std::move (close))
    {
        setWantsKeyboardFocus (true);
        closeB.setButtonText ("X"); closeB.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (closeB);
        startTimerHz (30);
    }

    // ---- construcción de la franja de controles
    // finish: 0 panel negro anodizado · 1 aluminio plateado · 2 azul anodizado
    enum Finish { Black = 0, Silver = 1, Navy = 2 };
    int section (const juce::String& t, int cols, int finish = Black) { secs.push_back ({ t, cols, finish }); return (int) secs.size() - 1; }
    juce::Slider& knob (int sec, const char* id, const juce::String& lab, std::function<juce::String (double)> fmt, bool bip = false)
    {
        auto* s = sliders.add (new juce::Slider()); addAndMakeVisible (s); sAtt.add (new SA (proc.apvts, pid (T, inst, id), *s));
        setupKnob (*s, col, std::move (fmt), false, bip); s->getProperties().set ("hw", secs[(size_t) sec].finish == Silver ? 2 : 1); auto* q = proc.param (T, inst, id); s->setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        s->onValueChange = [this] { repaint(); }; ctls.push_back ({ s, lab, sec, 0 }); return *s;
    }
    juce::Button& toggle (int sec, const char* id, const juce::String& lab)
    {
        auto* b = buttons.add (new juce::TextButton (lab)); b->setClickingTogglesState (true); addAndMakeVisible (b); bAtt.add (new BA (proc.apvts, pid (T, inst, id), *b));
        b->setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.3f)); b->setColour (juce::TextButton::textColourOnId, col.brighter (0.4f)); b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.55f));
        b->getProperties().set ("hw", secs[(size_t) sec].finish == Silver ? 2 : 1); b->getProperties().set ("col", (juce::int64) col.getARGB());
        b->onStateChange = [this] { repaint(); }; ctls.push_back ({ b, {}, sec, 1 }); return *b;
    }
    juce::ComboBox& combo (int sec, const char* id, const juce::String& lab, const juce::StringArray& items)
    {
        auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (items, 1); cAtt.add (new CA (proc.apvts, pid (T, inst, id), *c));
        c->setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b0c0e)); c->setColour (juce::ComboBox::outlineColourId, juce::Colours::black); c->setColour (juce::ComboBox::textColourId, juce::Colour (0xffffd9a0));
        c->onChange = [this] { repaint(); }; ctls.push_back ({ c, lab, sec, 2 }); return *c;
    }

    void resized() override
    {
        const auto pn = panel(); closeB.setBounds (pn.getRight() - 44, pn.getY() + 14, 28, 28);
        if (custom) { layoutCustom(); return; }
        const auto st = strip(); const float cell = cellW();
        int totalCols = 0; for (auto& s : secs) totalCols += s.cols;
        float x = (float) st.getX() + ((float) st.getWidth() - (cell * (float) totalCols + kGap * (float) (secs.size() - 1))) / 2;
        secX.clear();
        for (size_t si = 0; si < secs.size(); ++si)
        {
            const float w = cell * (float) secs[si].cols; secX.push_back ({ x, w }); int k = 0;
            for (auto& c : ctls) if (c.sec == (int) si)
            {
                const int row = k / secs[si].cols, colI = k % secs[si].cols; ++k;
                const float cx = x + cell * (float) colI, cy = (float) st.getY() + 30 + (float) row * kRowH;
                if (c.kind == 0) c.c->setBounds (juce::roundToInt (cx + cell / 2 - 31), juce::roundToInt (cy - 2), 62, 62);
                else if (c.kind == 1) c.c->setBounds (juce::roundToInt (cx + 5), juce::roundToInt (cy + 20), juce::roundToInt (cell - 10), 28);
                else c.c->setBounds (juce::roundToInt (cx + 4), juce::roundToInt (cy + 22), juce::roundToInt (cell - 8), 26);
            }
            x += w + kGap;
        }
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.66f));
        const auto pn = panel().toFloat(); g.setColour (juce::Colour (0xff131417)); g.fillRoundedRectangle (pn, 14); g.setColour (col.withAlpha (0.35f)); g.drawRoundedRectangle (pn, 14, 1.2f);
        g.setColour (ui::text()); g.setFont (font (20, true)); g.drawText (title, pn.withHeight (56).reduced (24, 0), juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (font (11)); g.drawText (hint, pn.withHeight (56).reduced (24, 0).withTrimmedRight (60), juce::Justification::centredRight);
        if (custom) { paintCustom (g); return; }
        const auto gr = graph();
        {   // la gráfica como la pantalla del equipo: marco metálico y cristal
            const auto fr = gr.expanded (7); juce::ColourGradient m (juce::Colour (0xff4a4d54), 0, fr.getY(), juce::Colour (0xff17181b), 0, fr.getBottom(), false); g.setGradientFill (m); g.fillRoundedRectangle (fr, 13);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (fr, 13, 1.f); g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawLine (fr.getX() + 12, fr.getY() + 1, fr.getRight() - 12, fr.getY() + 1, 1.f);
            for (auto pt : { fr.getTopLeft().translated (9, 9), fr.getTopRight().translated (-9, 9), fr.getBottomLeft().translated (9, -9), fr.getBottomRight().translated (-9, -9) }) screw (g, pt, 3.2f);
        }
        g.setColour (juce::Colour (0xff060708)); g.fillRoundedRectangle (gr, 8);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (gr.toNearestInt()); paintGraph (g, gr.reduced (10, 8));
          g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), 0, gr.getY(), juce::Colours::transparentWhite, 0, gr.getY() + gr.getHeight() * 0.35f, false)); g.fillRoundedRectangle (gr, 8); }
        g.setColour (juce::Colours::black); g.drawRoundedRectangle (gr, 8, 1.5f);
        // franja de controles: una caja por sección
        const auto st = strip();
        for (size_t si = 0; si < secs.size() && si < secX.size(); ++si)
        {
            const juce::Rectangle<float> box (secX[si].first - kPad, (float) st.getY(), secX[si].second + kPad * 2, (float) st.getHeight());
            faceplate (g, box, secs[si].finish, secs[si].title);
            faceplateExtras (g, (int) si, box, juce::Rectangle<float> (secX[si].first + cellW() * (float) (secs[si].cols - 1), (float) st.getY() + 26, cellW(), kRowH));
        }
        for (auto& c : ctls) if (c.label.isNotEmpty())
        {
            const auto b = c.c->getBounds(); const float cell = cellW(); const bool silver = secs[(size_t) c.sec].finish == Silver;
            const juce::Rectangle<float> lr ((float) b.getCentreX() - cell / 2, c.kind == 0 ? (float) b.getBottom() - 1 : (float) b.getY() - 15, cell, 13);
            g.setColour (silver ? juce::Colour (0xff1c1d20) : juce::Colours::white.withAlpha (0.82f)); g.setFont (font (9.5f, true)); g.drawText (c.label, lr, juce::Justification::centred);
            if (c.kind == 0) if (auto* sl = dynamic_cast<juce::Slider*> (c.c))
            {   // valor en una ventanita debajo del nombre
                const auto vr = juce::Rectangle<float> ((float) b.getCentreX() - 30, lr.getBottom() + 1, 60, 13); g.setColour (juce::Colour (0xff050506).withAlpha (silver ? 0.85f : 0.7f)); g.fillRoundedRectangle (vr, 3);
                g.setColour (col.brighter (0.5f)); g.setFont (font (9.5f)); g.drawText (sl->getTextFromValue (sl->getValue()), vr, juce::Justification::centred);
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! panel().contains (e.getPosition())) { if (onClose) onClose(); return; } if (graph().contains (e.position)) graphDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { graphDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { graphUp (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (graph().contains (e.position)) graphDouble (e); }
    void mouseMove (const juce::MouseEvent& e) override { graphMove (e); }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; } return false; }

protected:
    virtual void paintGraph (juce::Graphics&, juce::Rectangle<float>) {}
    // ventanas con diseño propio (reverb, delay, compresor): el marco lo pone la base, el resto la subclase
    bool custom = false;
    virtual void layoutCustom() {}
    virtual void paintCustom (juce::Graphics&) {}
    juce::Slider& mk (const char* id, juce::Colour c, std::function<juce::String (double)> fmt, bool showVal = false, bool bip = false)
    {
        auto* s = sliders.add (new juce::Slider()); addAndMakeVisible (s); sAtt.add (new SA (proc.apvts, pid (T, inst, id), *s));
        setupKnob (*s, c, std::move (fmt), showVal, bip); auto* q = proc.param (T, inst, id); s->setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        s->onValueChange = [this] { repaint(); }; return *s;
    }
    juce::Button& mkBtn (const char* id, const juce::String& text, juce::Colour c, int hw = 0)
    {
        auto* b = buttons.add (new juce::TextButton (text)); b->setClickingTogglesState (true); addAndMakeVisible (b); bAtt.add (new BA (proc.apvts, pid (T, inst, id), *b));
        b->setColour (juce::TextButton::buttonOnColourId, c.withAlpha (0.3f)); b->setColour (juce::TextButton::textColourOnId, c.brighter (0.4f)); b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.55f));
        b->getProperties().set ("col", (juce::int64) c.getARGB()); if (hw) b->getProperties().set ("hw", hw); b->onStateChange = [this] { repaint(); }; return *b;
    }
    static void pill (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, juce::Colour c, float fs = 12.5f)
    { g.setColour (juce::Colour (0xff0a0b0e).withAlpha (0.85f)); g.fillRoundedRectangle (r, r.getHeight() / 2); g.setColour (c.withAlpha (0.35f)); g.drawRoundedRectangle (r, r.getHeight() / 2, 1.f); g.setColour (ui::text()); g.setFont (font (fs)); g.drawText (t, r, juce::Justification::centred); }
    static void glowCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool on)
    {
        { juce::Path sh; sh.addRoundedRectangle (r, 16); juce::DropShadow (c.withAlpha (on ? 0.45f : 0.12f), 22, {}).drawForPath (g, sh); }
        g.setGradientFill (juce::ColourGradient (c.withAlpha (on ? 0.22f : 0.07f).overlaidWith (juce::Colour (0xff12131a).withAlpha (0.8f)), 0, r.getY(), juce::Colour (0xff0d0e12), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 16);
        g.setColour (c.withAlpha (on ? 0.9f : 0.3f)); g.drawRoundedRectangle (r, 16, on ? 2.f : 1.2f);
    }
    virtual void graphDown (const juce::MouseEvent&) {}
    virtual void graphDrag (const juce::MouseEvent&) {}
    virtual void graphUp (const juce::MouseEvent&) {}
    virtual void graphDouble (const juce::MouseEvent&) {}
    virtual void graphMove (const juce::MouseEvent&) {}
    virtual void tickAdv() {}
    virtual void faceplateExtras (juce::Graphics&, int /*section*/, juce::Rectangle<float> /*panel*/, juce::Rectangle<float> /*lastCell*/) {}
    static void screw (juce::Graphics& g, juce::Point<float> c, float r)
    {
        juce::ColourGradient m (juce::Colour (0xffd4d6db), c.x - r, c.y - r, juce::Colour (0xff5a5d63), c.x + r, c.y + r, false); g.setGradientFill (m); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.7f); g.drawLine (c.x - r * 0.65f, c.y - r * 0.3f, c.x + r * 0.65f, c.y + r * 0.3f, 1.f);
    }
    // frente de un equipo de rack: metal cepillado, orejas con agujeros y tornillos, nombre grabado
    void faceplate (juce::Graphics& g, juce::Rectangle<float> box, int finish, const juce::String& name)
    {
        const juce::Colour top = finish == Silver ? juce::Colour (0xffd9dbdf) : finish == Navy ? juce::Colour (0xff1f3550) : juce::Colour (0xff2a2c31),
                           bot = finish == Silver ? juce::Colour (0xff9ea2a9) : finish == Navy ? juce::Colour (0xff0f1c2c) : juce::Colour (0xff111215);
        { juce::Path sh; sh.addRoundedRectangle (box, 4); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, sh); }
        g.setGradientFill (juce::ColourGradient (top, 0, box.getY(), bot, 0, box.getBottom(), false)); g.fillRoundedRectangle (box, 4);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (box.toNearestInt()); juce::Random rnd (17);   // cepillado
          for (float y = box.getY(); y < box.getBottom(); y += 1.5f) { g.setColour ((finish == Silver ? juce::Colours::white : juce::Colours::white).withAlpha (rnd.nextFloat() * (finish == Silver ? 0.12f : 0.035f))); g.drawHorizontalLine ((int) y, box.getX(), box.getRight()); } }
        g.setColour (juce::Colours::white.withAlpha (finish == Silver ? 0.6f : 0.14f)); g.drawLine (box.getX() + 2, box.getY() + 1, box.getRight() - 2, box.getY() + 1, 1.f);
        g.setColour (juce::Colours::black.withAlpha (0.65f)); g.drawRoundedRectangle (box, 4, 1.f);
        // orejas del rack
        for (int side = 0; side < 2; ++side)
        {
            const juce::Rectangle<float> ear (side ? box.getRight() - kEar : box.getX(), box.getY(), kEar, box.getHeight());
            g.setColour (juce::Colours::black.withAlpha (finish == Silver ? 0.12f : 0.3f)); g.fillRect (ear);
            g.setColour (juce::Colours::black.withAlpha (0.4f)); g.drawVerticalLine ((int) (side ? ear.getX() : ear.getRight()), box.getY() + 3, box.getBottom() - 3);
            for (float yy : { box.getY() + 16, box.getBottom() - 16 })
            { const juce::Rectangle<float> slot (ear.getCentreX() - 3.5f, yy - 6, 7, 12); g.setColour (juce::Colour (0xff050506)); g.fillRoundedRectangle (slot, 3.5f); screw (g, slot.getCentre(), 3.4f); }
        }
        // nombre grabado (con su sombra) y una línea fina
        const auto tr = box.reduced (kEar + 8, 0).withHeight (24).translated (0, 3); const bool lt = finish == Silver;
        spacedText (g, name, tr.translated (0, 1), 10.5f, 2.f, lt ? juce::Colours::white.withAlpha (0.7f) : juce::Colours::black.withAlpha (0.8f), true);
        spacedText (g, name, tr, 10.5f, 2.f, lt ? juce::Colour (0xff1b1c1f) : col.brighter (0.35f), true);
        g.setColour (lt ? juce::Colours::black.withAlpha (0.18f) : col.withAlpha (0.35f)); g.drawHorizontalLine ((int) tr.getBottom() + 1, box.getX() + kEar + 10, box.getRight() - kEar - 10);
    }
    float val (const char* id) const { auto* q = proc.param (T, inst, id); return q->convertFrom0to1 (q->getValue()); }
    void setVal (const char* id, float v) { auto* q = proc.param (T, inst, id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    void begin (const char* id) { proc.param (T, inst, id)->beginChangeGesture(); }
    void end (const char* id) { proc.param (T, inst, id)->endChangeGesture(); }
    juce::Rectangle<int> panel() const { return getLocalBounds().reduced (juce::jmax (20, (getWidth() - 1500) / 2), 26); }
    juce::Rectangle<int> strip() const
    {
        int rows = 1; std::vector<int> n (secs.size(), 0); for (auto& c : ctls) ++n[(size_t) c.sec];
        for (size_t s = 0; s < secs.size(); ++s) rows = juce::jmax (rows, (n[s] + secs[s].cols - 1) / juce::jmax (1, secs[s].cols));
        const auto p = panel(); const int h = 34 + juce::roundToInt ((float) rows * kRowH); return { p.getX() + 20, p.getBottom() - h - 16, p.getWidth() - 40, h };
    }
    virtual juce::Rectangle<float> graph() const { const auto p = panel(), s = strip(); return juce::Rectangle<int> (p.getX() + 20, p.getY() + 60, p.getWidth() - 40, s.getY() - p.getY() - 74).toFloat(); }
    float cellW() const { int c = 0; for (auto& s : secs) c += s.cols; const auto st = strip(); return juce::jmin (92.f, ((float) st.getWidth() - kGap * (float) (secs.size() - 1) - kPad * 2) / (float) juce::jmax (1, c)); }
    static juce::String hzS (double v) { return v >= 1000 ? juce::String (v / 1000, v >= 10000 ? 1 : 2) + "k" : juce::String (juce::roundToInt (v)); }
    static juce::String msS (double v) { return v < 1000 ? juce::String (v, v < 10 ? 2 : (v < 100 ? 1 : 0)) + " ms" : juce::String (v / 1000, 2) + " s"; }
    static float lx (juce::Rectangle<float> r, double f) { return r.getX() + r.getWidth() * (float) (std::log (f / 20) / std::log (1000.0)); }
    static double xf (juce::Rectangle<float> r, float x) { return 20 * std::pow (1000.0, juce::jlimit (0.f, 1.f, (x - r.getX()) / r.getWidth())); }
    void freqGrid (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setFont (font (10)); for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 }) { const float x = lx (r, f); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (hzS (f), juce::Rectangle<float> (x - 20, r.getBottom() - 14, 40, 14), juce::Justification::centred); }
    }

    DonatelloRackProcessor& proc; const Type T; const int inst; juce::String title, hint; juce::Colour col; std::function<void()> onClose;
    static constexpr float kRowH = 104, kGap = 52, kPad = 22, kEar = 16;

private:
    void timerCallback() override { tickAdv(); }
    struct Ctl { juce::Component* c; juce::String label; int sec, kind; };
    struct Sec { juce::String title; int cols, finish; };
    std::vector<Sec> secs; std::vector<Ctl> ctls; std::vector<std::pair<float, float>> secX;
    juce::TextButton closeB; juce::OwnedArray<juce::Slider> sliders; juce::OwnedArray<juce::TextButton> buttons; juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<SA> sAtt; juce::OwnedArray<BA> bAtt; juce::OwnedArray<CA> cAtt;
};

inline juce::String pct0 (double v) { return juce::String (juce::roundToInt (v)) + "%"; }

// ================================================================ TRIPLE SPACE · 3 REVERBS (Room / Plate / Hall + EQ)
class TripleAdv : public AdvWin
{
public:
    TripleAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Triple, i, juce::String::fromUTF8 ("TRIPLE SPACE  ·  3 REVERBS"), std::move (c))
    {
        custom = true; hint = juce::String::fromUTF8 ("EQ: clic crea una banda · arrastra · rueda: ancho · doble clic: quitar · clic derecho: tipo");
        mixK = &mk ("amt", juce::Colour (0xffa855f7), pct0, true); outK = &mk ("out", juce::Colours::white, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true, true);
        const char* L[3] = { "r", "p", "h" }; const char* lv[3] = { "rm", "pl", "hl" };
        for (int k = 0; k < 3; ++k)
        {
            const auto lc = layerCol (k); const juce::String b (L[k]);
            pw[k] = std::make_unique<PowerButton> (lc); addAndMakeVisible (*pw[k]); pwA[k] = std::make_unique<BA> (proc.apvts, pid (T, inst, (b + "On").toRawUTF8()), *pw[k]); pw[k]->onStateChange = [this] { repaint(); };
            lvl[k] = &mk (lv[k], lc, pct0, true);
            dec[k] = &mk ((b + "Dec").toRawUTF8(), lc, [this, k] (double v) { return juce::String (kRT[k] * val ("dec") * v, 1) + " s"; }, true);
            pre[k] = &mk ((b + "Pre").toRawUTF8(), lc, [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; });
            sz[k] = &mk ((b + "Sz").toRawUTF8(), lc, pct0);
        }
        const auto g = juce::Colour (0xff9aa3b5);
        gen[0] = &mk ("dec", g, [] (double v) { return juce::String::fromUTF8 ("×") + juce::String (v, 2); });
        gen[1] = &mk ("pre", g, [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; });
        gen[2] = &mk ("duck", g, [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
        gen[3] = &mk ("drel", g, [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0, 2) + " s"; });
        gen[4] = &mk ("width", g, pct0);
    }

private:
    static juce::Colour layerCol (int k) { return k == 0 ? juce::Colour (0xff38bdf8) : k == 1 ? juce::Colour (0xffb26bff) : juce::Colour (0xff2ee59d); }
    static juce::Colour bandCol (int k) { const juce::uint32 c[4] = { 0xff38bdf8, 0xffb26bff, 0xffff5fa2, 0xff2ee59d }; return juce::Colour (c[k]); }
    static constexpr double kRT[3] = { 0.4, 1.5, 3.0 };
    juce::Rectangle<int> eqBox() const { const auto p = panel(); const int h = juce::jlimit (150, 250, p.getHeight() - 60 - 18 - 64 - 300); return { p.getX() + 20, p.getY() + 62, p.getWidth() - 300, h }; }
    juce::Rectangle<float> graph() const override { return eqBox().toFloat().reduced (14, 12); }
    juce::Rectangle<int> card (int k) const { const auto p = panel(); const auto e = eqBox(); const int y = e.getBottom() + 18, h = p.getBottom() - 70 - y, w = (p.getWidth() - 40 - 32) / 3; return { p.getX() + 20 + k * (w + 16), y, w, h }; }
    juce::Rectangle<int> genBar() const { const auto p = panel(); return { p.getX() + 20, p.getBottom() - 60, p.getWidth() - 40, 46 }; }
    void layoutCustom() override
    {
        const auto e = eqBox(); const int rx = e.getRight() + 24, rw = panel().getRight() - 20 - rx;
        mixK->setBounds (rx + rw / 4 - 50, e.getY() + 40, 100, 100); outK->setBounds (rx + rw * 3 / 4 - 50, e.getY() + 40, 100, 100);
        for (int k = 0; k < 3; ++k)
        {
            const auto c = card (k); pw[k]->setBounds (c.getX() + 16, c.getY() + 16, 34, 34);
            const int big = juce::jmin (100, c.getHeight() / 3), y1 = c.getY() + 66;
            lvl[k]->setBounds (c.getX() + c.getWidth() / 4 - big / 2 + 10, y1, big, big); dec[k]->setBounds (c.getX() + c.getWidth() * 3 / 4 - big / 2 - 10, y1, big, big);
            const int sm = 52, y2 = c.getBottom() - 92;
            pre[k]->setBounds (c.getX() + c.getWidth() / 4 - sm / 2 + 10, y2, sm, sm); sz[k]->setBounds (c.getX() + c.getWidth() * 3 / 4 - sm / 2 - 10, y2, sm, sm);
        }
        const auto gb = genBar(); const int cw = (gb.getWidth() - 110) / 5;
        for (int k = 0; k < 5; ++k) gen[k]->setBounds (gb.getX() + 110 + k * cw, gb.getY() + 2, 42, 42);
    }
    void paintCustom (juce::Graphics& g) override
    {
        // ---- EQ
        const auto e = eqBox().toFloat(); g.setColour (juce::Colour (0xff0b0c10)); g.fillRoundedRectangle (e, 14); g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (e, 14, 1);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (e.toNearestInt()); paintEq (g, graph()); }
        // ---- MIX / OUT
        const auto mxr = mixK->getBounds(), otr = outK->getBounds();
        for (auto [b, t] : { std::pair<juce::Rectangle<int>, const char*> { mxr, "MIX" }, { otr, "OUT" } })
        { g.setColour (ui::text()); g.setFont (font (16, true)); g.drawText (t, b.withY (b.getY() - 30).withHeight (24), juce::Justification::centred); }
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawVerticalLine ((mxr.getRight() + otr.getX()) / 2, (float) mxr.getY() - 20, (float) mxr.getBottom() + 10);
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText ("TODAS LAS CAPAS", juce::Rectangle<int> (mxr.getX() - 20, mxr.getBottom() + 8, otr.getRight() - mxr.getX() + 40, 14), juce::Justification::centred);
        // ---- capas
        const char* nm[3] = { "ROOM", "PLATE", "HALL" }; const char* sub[3] = { "Corta y natural", "Brillante y densa", "Grande y envolvente" };
        for (int k = 0; k < 3; ++k)
        {
            const auto c = card (k).toFloat(); const auto lc = layerCol (k); const bool on = pw[k]->getToggleState(); glowCard (g, c, lc, on);
            g.setColour (on ? ui::text() : ui::dim()); g.setFont (font (22, true)); g.drawText (nm[k], juce::Rectangle<float> (c.getX() + 60, c.getY() + 12, 200, 26), juce::Justification::centredLeft);
            g.setColour (lc.withAlpha (on ? 0.9f : 0.4f)); g.setFont (font (12.5f)); g.drawText (juce::String::fromUTF8 (sub[k]), juce::Rectangle<float> (c.getX() + 60, c.getY() + 36, 220, 16), juce::Justification::centredLeft);
            icon (g, k, juce::Rectangle<float> (c.getRight() - 64, c.getY() + 12, 46, 40), lc.withAlpha (on ? 1.f : 0.35f));
            for (auto [s, t] : { std::pair<juce::Slider*, const char*> { lvl[k], "MIX" }, { dec[k], "DECAY" } })
            { const auto b = s->getBounds().toFloat(); g.setColour (ui::text()); g.setFont (font (13, true)); g.drawText (t, b.withY (b.getBottom() + 2).withHeight (16), juce::Justification::centred); }
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (pre[k]->getY() - 14, c.getX() + 18, c.getRight() - 18);
            for (auto [s, t] : { std::pair<juce::Slider*, const char*> { pre[k], "PRE-DELAY" }, { sz[k], "SIZE" } })
            { const auto b = s->getBounds().toFloat(); g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (11.5f, true)); g.drawText (t, b.withY (b.getBottom() + 1).withHeight (14).expanded (30, 0), juce::Justification::centred);
              pill (g, juce::Rectangle<float> (b.getCentreX() - 38, b.getBottom() + 16, 76, 20), s->getTextFromValue (s->getValue()), lc, 11.5f); }
        }
        // ---- general
        const auto gb = genBar().toFloat(); g.setColour (juce::Colour (0xff0d0e12)); g.fillRoundedRectangle (gb, 12); g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (gb, 12, 1);
        g.setColour (ui::dim()); g.setFont (font (11, true)); g.drawText ("GENERAL", juce::Rectangle<float> (gb.getX() + 18, gb.getY(), 90, gb.getHeight()), juce::Justification::centredLeft);
        const char* gn[5] = { "DECAY (TODAS)", "PRE-DELAY", "DUCK", "RELEASE", "WIDTH" };
        for (int k = 0; k < 5; ++k) { const auto b = gen[k]->getBounds().toFloat(); g.setColour (ui::text().withAlpha (0.8f)); g.setFont (font (10.5f, true)); g.drawText (gn[k], juce::Rectangle<float> (b.getRight() + 8, b.getY() + 4, 140, 14), juce::Justification::centredLeft);
            g.setColour (juce::Colour (0xffc9d1e0)); g.setFont (font (12.5f)); g.drawText (gen[k]->getTextFromValue (gen[k]->getValue()), juce::Rectangle<float> (b.getRight() + 8, b.getY() + 20, 140, 16), juce::Justification::centredLeft); }
    }
    static void icon (juce::Graphics& g, int k, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p; const auto m = r.getCentre(); const float s = r.getHeight() * 0.42f;
        if (k == 0) { const float dx = s * 0.87f, dy = s * 0.5f; p.startNewSubPath (m.x, m.y - s); p.lineTo (m.x + dx, m.y - s + dy); p.lineTo (m.x + dx, m.y + dy); p.lineTo (m.x, m.y + s); p.lineTo (m.x - dx, m.y + dy); p.lineTo (m.x - dx, m.y - s + dy); p.closeSubPath();
                      p.startNewSubPath (m.x - dx, m.y - s + dy); p.lineTo (m.x, m.y); p.lineTo (m.x + dx, m.y - s + dy); p.startNewSubPath (m.x, m.y); p.lineTo (m.x, m.y + s); }
        else if (k == 1) { p.startNewSubPath (r.getX() + 4, m.y + 6); p.lineTo (r.getX() + 16, m.y - 8); p.lineTo (r.getRight() - 2, m.y - 8); p.lineTo (r.getRight() - 14, m.y + 6); p.closeSubPath(); p.startNewSubPath (r.getX() + 4, m.y + 6); p.lineTo (r.getX() + 4, m.y + 10); p.lineTo (r.getRight() - 14, m.y + 10); p.lineTo (r.getRight() - 2, m.y - 4); p.lineTo (r.getRight() - 2, m.y - 8); }
        else for (int a = 0; a < 3; ++a) { const float rr = s * (1.f - a * 0.28f); p.startNewSubPath (m.x - rr, r.getBottom() - 2); p.lineTo (m.x - rr, m.y); p.addCentredArc (m.x, m.y, rr, rr, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false); p.lineTo (m.x + rr, r.getBottom() - 2); }
        glowStroke (g, p, c, 1.8f, 8);
    }
    // ---------------- EQ de la reverb (mismo manejo que el EQ de Sweet Trick)
    juce::String bid (int k, const char* s) const { return "q" + juce::String (k + 1) + s; }
    float bv (int k, const char* s) const { return val (bid (k, s).toRawUTF8()); }
    double bandDb (int k, double f) const { const int t = juce::roundToInt (bv (k, "t")); return dn::biquadMagDb (dn::TripleSpaceWetEQ::bandCoefs (t, bv (k, "f"), t == 3 ? -30.0 : bv (k, "g"), bv (k, "q"), 48000), f, 48000); }
    double totalDb (double f) const
    {
        double db = 0; for (int k = 0; k < 4; ++k) if (bv (k, "on") > 0.5f) db += bandDb (k, f);
        const double lc = val ("lc"), hc = val ("hc"); if (lc > 20.5) db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::HighPass, lc, 48000, 0.7071, 0), f, 48000); if (hc < 19900) db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::LowPass, hc, 48000, 0.7071, 0), f, 48000);
        return db;
    }
    float ey (juce::Rectangle<float> r, double db) const { return juce::jlimit (r.getY(), r.getBottom() - 14, r.getCentreY() - 7 - (float) (db / 15) * (r.getHeight() - 14) * 0.5f); }
    juce::Point<float> ptOf (int k, juce::Rectangle<float> r) const
    {
        if (k == 4) { const double f = std::max (22.0, (double) val ("lc")); return { lx (r, f), ey (r, totalDb (f)) }; }
        if (k == 5) { const double f = std::min (19000.0, (double) val ("hc")); return { lx (r, f), ey (r, totalDb (f)) }; }
        const int t = juce::roundToInt (bv (k, "t")); return { lx (r, bv (k, "f")), ey (r, t == 3 ? 0.0 : bv (k, "g")) };
    }
    int hitPt (juce::Point<float> p) const { const auto r = graph(); for (int k = 0; k < 4; ++k) if (bv (k, "on") > 0.5f && ptOf (k, r).getDistanceFrom (p) < 11) return k; for (int k = 4; k < 6; ++k) if (ptOf (k, r).getDistanceFrom (p) < 11) return k; return -1; }
    void paintEq (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setFont (font (10)); for (int db : { 12, 6, 0, -6, -12 }) { const float y = ey (r, db); g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.1f : 0.05f)); g.drawHorizontalLine ((int) y, r.getX() + 30, r.getRight()); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText ((db > 0 ? "+" : "") + juce::String (db), juce::Rectangle<float> (r.getX(), y - 7, 26, 14), juce::Justification::right); }
        freqGrid (g, r);
        juce::Path p; for (int i = 0; i <= 220; ++i) { const double f = 20 * std::pow (1000.0, i / 220.0); const float x = lx (r, f), y = ey (r, totalDb (f)); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
        juce::Path f = p; f.lineTo (r.getRight(), ey (r, 0)); f.lineTo (r.getX(), ey (r, 0)); f.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff38bdf8).withAlpha (0.28f), r.getX(), 0, juce::Colour (0xff2ee59d).withAlpha (0.28f), r.getRight(), 0, false)); g.fillPath (f);
        { juce::ColourGradient cg (juce::Colour (0xff38bdf8), r.getX(), 0, juce::Colour (0xff2ee59d), r.getRight(), 0, false); cg.addColour (0.5, juce::Colour (0xffb26bff)); g.setGradientFill (cg); g.strokePath (p, juce::PathStrokeType (2.4f)); }
        for (int k = 0; k < 6; ++k)
        {
            if (k < 4 && bv (k, "on") < 0.5f) continue; const auto pt = ptOf (k, r); const bool h = hover == k || drag == k; const auto c = k < 4 ? bandCol (k) : juce::Colours::white;
            g.setColour (c.withAlpha (0.25f)); g.fillEllipse (pt.x - 13, pt.y - 13, 26, 26); g.setColour (c); g.fillEllipse (pt.x - (h ? 8.f : 6.5f), pt.y - (h ? 8.f : 6.5f), h ? 16.f : 13.f, h ? 16.f : 13.f);
            g.setColour (juce::Colours::white); g.drawEllipse (pt.x - (h ? 8.f : 6.5f), pt.y - (h ? 8.f : 6.5f), h ? 16.f : 13.f, h ? 16.f : 13.f, 1.5f);
            if (h)
            {
                juce::String t; if (k < 4) { const int ty = juce::roundToInt (bv (k, "t")); t = juce::String (juce::StringArray { "Bell", "Low Shelf", "High Shelf", "Notch" }[ty]) + "  " + hzS (bv (k, "f")) + " Hz" + (ty == 3 ? juce::String() : "  " + juce::String (bv (k, "g"), 1) + " dB"); }
                else t = k == 4 ? (val ("lc") <= 20.5f ? juce::String ("LOW CUT OFF") : "LOW CUT " + hzS (val ("lc")) + " Hz") : (val ("hc") >= 19900 ? juce::String ("HIGH CUT OFF") : "HIGH CUT " + hzS (val ("hc")) + " Hz");
                g.setColour (ui::text()); g.setFont (font (11.5f, true)); g.drawText (t, juce::Rectangle<float> (pt.x - 120, pt.y - 30, 240, 14), juce::Justification::centred);
            }
        }
        g.setColour (ui::dim()); g.setFont (font (11, true)); g.drawText ("EQ DE LA REVERB", r.withHeight (14), juce::Justification::topRight);
    }
    void graphDown (const juce::MouseEvent& e) override
    {
        const auto r = graph(); drag = hitPt (e.position);
        if (e.mods.isPopupMenu()) { if (drag >= 0 && drag < 4) menu (drag); drag = -1; return; }
        if (drag < 0)
        {   // clic en un hueco: enciende la primera banda libre ahí
            for (int k = 0; k < 4; ++k) if (bv (k, "on") < 0.5f)
            {
                const double f = xf (r, e.position.x); const double db = juce::jlimit (-15.0, 15.0, (double) ((r.getCentreY() - 7 - e.position.y) / ((r.getHeight() - 14) * 0.5f) * 15));
                for (auto id : { "on", "t", "f", "g" }) begin (bid (k, id).toRawUTF8());
                setVal (bid (k, "t").toRawUTF8(), f < 120 ? 1.f : f > 9000 ? 2.f : 0.f); setVal (bid (k, "f").toRawUTF8(), (float) f); setVal (bid (k, "g").toRawUTF8(), (float) db); setVal (bid (k, "on").toRawUTF8(), 1.f);
                for (auto id : { "on", "t" }) end (bid (k, id).toRawUTF8()); drag = k; ends = true; break;
            }
            if (drag < 0) return;
        }
        else if (drag < 4) { begin (bid (drag, "f").toRawUTF8()); begin (bid (drag, "g").toRawUTF8()); ends = true; }
        else { begin (drag == 4 ? "lc" : "hc"); ends = true; }
        repaint();
    }
    void graphDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return; const auto r = graph(); const double f = xf (r, e.position.x);
        if (drag < 4) { setVal (bid (drag, "f").toRawUTF8(), (float) f); setVal (bid (drag, "g").toRawUTF8(), (float) juce::jlimit (-18.0, 18.0, (double) ((r.getCentreY() - 7 - e.position.y) / ((r.getHeight() - 14) * 0.5f) * 15))); }
        else if (drag == 4) setVal ("lc", (float) juce::jlimit (20.0, 1000.0, f)); else setVal ("hc", (float) juce::jlimit (1000.0, 20000.0, f));
        repaint();
    }
    void graphUp (const juce::MouseEvent&) override
    {
        if (drag >= 0 && ends) { if (drag < 4) { end (bid (drag, "f").toRawUTF8()); end (bid (drag, "g").toRawUTF8()); } else end (drag == 4 ? "lc" : "hc"); }
        drag = -1; ends = false; repaint();
    }
    void graphDouble (const juce::MouseEvent& e) override
    {
        const int k = hitPt (e.position); if (k < 0) return;
        if (k < 4) { begin (bid (k, "on").toRawUTF8()); setVal (bid (k, "on").toRawUTF8(), 0); end (bid (k, "on").toRawUTF8()); }
        else { const char* id = k == 4 ? "lc" : "hc"; begin (id); setVal (id, k == 4 ? 20.f : 20000.f); end (id); }
        repaint();
    }
    void graphMove (const juce::MouseEvent& e) override { const int h = graph().contains (e.position) ? hitPt (e.position) : -1; if (h != hover) { hover = h; repaint(); } setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : graph().contains (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int k = hitPt (e.position); if (k < 0 || k > 3) return; const auto id = bid (k, "q");
        begin (id.toRawUTF8()); setVal (id.toRawUTF8(), juce::jlimit (0.1f, 18.f, bv (k, "q") * std::pow (1.15f, (w.deltaY > 0 ? 1.f : -1.f) * (w.isReversed ? -1.f : 1.f)))); end (id.toRawUTF8()); repaint();
    }
    void menu (int k)
    {
        juce::PopupMenu m; const int t = juce::roundToInt (bv (k, "t")); const char* nm[4] = { "Bell", "Low Shelf", "High Shelf", "Notch" };
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, nm[i], true, i == t); m.addSeparator(); m.addItem (10, "Quitar banda");
        juce::Component::SafePointer<TripleAdv> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, k] (int r) { if (safe == nullptr || r == 0) return; auto* s = safe.getComponent();
            const auto id = r == 10 ? s->bid (k, "on") : s->bid (k, "t"); s->begin (id.toRawUTF8()); s->setVal (id.toRawUTF8(), r == 10 ? 0.f : (float) (r - 1)); s->end (id.toRawUTF8()); s->repaint(); });
    }
    juce::Slider *mixK = nullptr, *outK = nullptr, *lvl[3] {}, *dec[3] {}, *pre[3] {}, *sz[3] {}, *gen[5] {};
    std::unique_ptr<PowerButton> pw[3]; std::unique_ptr<BA> pwA[3];
    int drag = -1, hover = -1; bool ends = false;
};

// ================================================================ ECHOLOGY · 3 DELAY (línea de tiempo + tres motores)
class EchoAdv : public AdvWin
{
public:
    EchoAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Echo, i, juce::String::fromUTF8 ("ECHOLOGY  ·  3 DELAY"), std::move (c))
    {
        custom = true;
        for (int e = 0; e < 3; ++e)
        {
            const auto ec = engCol (e); const juce::String n (e + 1);
            pw[e] = std::make_unique<PowerButton> (ec); addAndMakeVisible (*pw[e]); pwA[e] = std::make_unique<BA> (proc.apvts, pid (T, inst, ("on" + n).toRawUTF8()), *pw[e]); pw[e]->onStateChange = [this] { repaint(); };
            tK[e] = &mk (("tm" + n).toRawUTF8(), ec, [this, e] (double v) { return v < 20 ? msS (tSec (e) * 1000) : msS (v); }, true);
            fbK[e] = &mk (("fb" + n).toRawUTF8(), ec, [] (double v) { return v < 0 ? juce::String ("AUTO") : pct0 (v); }, true);
            hpK[e] = &mk (("hp" + n).toRawUTF8(), ec, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v) + " Hz"; });
            lpK[e] = &mk (("lp" + n).toRawUTF8(), ec, [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzS (v) + " Hz"; });
            duK[e] = &mk (("du" + n).toRawUTF8(), ec, [] (double v) { return v < 0 ? juce::String ("AUTO") : pct0 (v); });
            mxK[e] = &mk (("a" + n).toRawUTF8(), ec, pct0);
            for (int d = 0; d < 2; ++d) { auto* b = arrows.add (new juce::TextButton (d ? juce::String::fromUTF8 ("▶") : juce::String::fromUTF8 ("◀"))); addAndMakeVisible (b); b->onClick = [this, e, d] { step (e, d ? 1 : -1); }; }
        }
        for (int m = 0; m < 2; ++m) { auto* b = modeB.add (new juce::TextButton (m ? "PARALELO" : "SERIAL")); addAndMakeVisible (b); b->setClickingTogglesState (false); b->getProperties().set ("col", (juce::int64) 0xff22d3ee);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff22d3ee).withAlpha (0.25f)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff67e8f9)); b->onClick = [this, m] { begin ("serial"); setVal ("serial", m ? 0.f : 1.f); end ("serial"); syncButtons(); }; }
        const char* tn[3] = { "CLEAN", "ANALOG", "TAPE" };
        for (int t = 0; t < 3; ++t) { auto* b = toneB.add (new juce::TextButton (tn[t])); addAndMakeVisible (b); b->setClickingTogglesState (false); b->getProperties().set ("col", (juce::int64) 0xff22d3ee);
            b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff22d3ee).withAlpha (0.25f)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff67e8f9)); b->onClick = [this, t] { begin ("tone"); setVal ("tone", (float) t); end ("tone"); syncButtons(); }; }
        wetK = &mk ("wet", juce::Colour (0xff22d3ee), pct0, true); outK = &mk ("out", juce::Colours::white, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true, true);
        dkPw = std::make_unique<PowerButton> (juce::Colour (0xff22d3ee)); addAndMakeVisible (*dkPw); dkA = std::make_unique<BA> (proc.apvts, pid (T, inst, "dkOn"), *dkPw);
        dkS.setSliderStyle (juce::Slider::LinearHorizontal); dkS.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); addAndMakeVisible (dkS); dkSA = std::make_unique<SA> (proc.apvts, pid (T, inst, "dk"), dkS); dkS.onValueChange = [this] { repaint(); };
        syncB = &mkBtn ("sync", "SYNC DAW", juce::Colour (0xff22d3ee));
        syncButtons();
    }

private:
    static juce::Colour engCol (int e) { return e == 0 ? juce::Colour (0xff22d3ee) : e == 1 ? juce::Colour (0xffc084fc) : juce::Colour (0xfffbbf24); }
    double bpm() const { return val ("sync") > 0.5f ? proc.hostBpm.load() : (double) val ("bpm"); }
    double tSec (int e) const { return proc.echoSeconds (inst, e, bpm()); }
    bool engOn (int e) const { return val (("on" + juce::String (e + 1)).toRawUTF8()) > 0.5f; }
    double fbOf (int e) const { const float f = val (("fb" + juce::String (e + 1)).toRawUTF8()); if (f >= 0) return f / 100.0; const double a = val (("a" + juce::String (e + 1)).toRawUTF8()) / 100.0; return dn::Echology::kE[(size_t) e].fb * std::pow (a, 0.8); }
    double mixOf (int e) const { if (! engOn (e)) return 0; const double a = val (("a" + juce::String (e + 1)).toRawUTF8()) / 100.0; return dn::Echology::kE[(size_t) e].mix * std::pow (a, 1.25) * val ("wet") / 100.0; }
    void step (int e, int d)
    {
        const juce::String n (e + 1); const int cnt = echoTimes (e).size(), cur = juce::roundToInt (val (("t" + n).toRawUTF8()));
        begin (("t" + n).toRawUTF8()); setVal (("t" + n).toRawUTF8(), (float) ((cur + d + cnt) % cnt)); end (("t" + n).toRawUTF8());
        begin (("tm" + n).toRawUTF8()); setVal (("tm" + n).toRawUTF8(), 0); end (("tm" + n).toRawUTF8()); repaint();
    }
    void syncButtons() { const bool ser = val ("serial") > 0.5f; modeB[0]->setToggleState (ser, juce::dontSendNotification); modeB[1]->setToggleState (! ser, juce::dontSendNotification);
                         const int t = juce::roundToInt (val ("tone")); for (int k = 0; k < 3; ++k) toneB[k]->setToggleState (k == t, juce::dontSendNotification); repaint(); }
    juce::Rectangle<float> graph() const override { const auto p = panel(); const int h = juce::jlimit (110, 200, p.getHeight() - 60 - 16 - 76 - 345); return juce::Rectangle<int> (p.getX() + 20, p.getY() + 64, p.getWidth() - 40, h).toFloat(); }
    juce::Rectangle<int> card (int e) const { const auto p = panel(); const int y = (int) graph().getBottom() + 16, h = p.getBottom() - 76 - y, w = (p.getWidth() - 40 - 32) / 3; return { p.getX() + 20 + e * (w + 16), y, w, h }; }
    juce::Rectangle<int> bar() const { const auto p = panel(); return { p.getX() + 20, p.getBottom() - 64, p.getWidth() - 40, 50 }; }
    void layoutCustom() override
    {
        const auto p = panel(); const int hx = p.getX() + 380;
        modeB[0]->setBounds (hx, p.getY() + 14, 96, 30); modeB[1]->setBounds (hx + 98, p.getY() + 14, 96, 30);
        wetK->setBounds (p.getRight() - 380, p.getY() + 6, 46, 46); outK->setBounds (p.getRight() - 200, p.getY() + 6, 46, 46);
        for (int e = 0; e < 3; ++e)
        {
            const auto c = card (e); pw[e]->setBounds (c.getX() + 14, c.getY() + 14, 32, 32);
            const int ty = c.getY() + 62; arrows[e * 2]->setBounds (c.getX() + 24, ty, 34, 36); arrows[e * 2 + 1]->setBounds (c.getRight() - 58, ty, 34, 36);
            const int big = juce::jlimit (64, 92, c.getHeight() - 250), y1 = ty + 50;
            tK[e]->setBounds (c.getX() + c.getWidth() / 4 - big / 2 + 8, y1, big, big); fbK[e]->setBounds (c.getX() + c.getWidth() * 3 / 4 - big / 2 - 8, y1, big, big);
            const int sm = 46, y2 = c.getBottom() - 84, cw = (c.getWidth() - 20) / 4;
            juce::Slider* row[4] = { hpK[e], lpK[e], duK[e], mxK[e] }; for (int k = 0; k < 4; ++k) row[k]->setBounds (c.getX() + 10 + k * cw + cw / 2 - sm / 2, y2, sm, sm);
        }
        const auto b = bar(); for (int t = 0; t < 3; ++t) toneB[t]->setBounds (b.getX() + 80 + t * 92, b.getY() + 10, 90, 30);
        dkPw->setBounds (b.getX() + 560, b.getY() + 10, 30, 30); dkS.setBounds (b.getX() + 600, b.getY() + 8, 260, 34);
        syncB->setBounds (b.getRight() - 250, b.getY() + 10, 100, 30);
    }
    void paintCustom (juce::Graphics& g) override
    {
        const auto p = panel();
        for (auto [s, t] : { std::pair<juce::Slider*, const char*> { wetK, "MIX" }, { outK, "OUT" } })
        { const auto b = s->getBounds(); g.setColour (ui::text()); g.setFont (font (15, true)); g.drawText (t, b.getX() - 50, b.getY(), 46, b.getHeight(), juce::Justification::centredRight);
          pill (g, juce::Rectangle<float> ((float) b.getRight() + 6, (float) b.getCentreY() - 11, 72, 22), s->getTextFromValue (s->getValue()), juce::Colour (0xff22d3ee), 11.5f); }
        // línea de tiempo
        const auto gr = graph(); g.setColour (juce::Colour (0xff07080a)); g.fillRoundedRectangle (gr, 12); g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (gr, 12, 1);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (gr.toNearestInt()); paintTimeline (g, gr.reduced (10, 8)); }
        const char* nm[3] = { "SLAPBACK", "STEREO", "LONG" }; const char* sub[3] = { "ECO CORTO", "PING-PONG", "ECO LARGO" };
        for (int e = 0; e < 3; ++e)
        {
            const auto c = card (e).toFloat(); const auto ec = engCol (e); const bool on = pw[e]->getToggleState(); glowCard (g, c, ec, on);
            g.setColour (on ? ui::text() : ui::dim()); g.setFont (font (21, true)); g.drawText (nm[e], c.withHeight (40).withTrimmedTop (8), juce::Justification::centred);
            g.setColour (ec.withAlpha (on ? 0.9f : 0.4f)); g.setFont (font (11.5f, true)); g.drawText (sub[e], c.withY (c.getY() + 34).withHeight (16), juce::Justification::centred);
            // selector de tiempo
            const auto ab = arrows[e * 2]->getBounds(), bb = arrows[e * 2 + 1]->getBounds(); const juce::Rectangle<float> disp ((float) ab.getRight() + 6, (float) ab.getY(), (float) (bb.getX() - ab.getRight() - 12), (float) ab.getHeight());
            g.setColour (juce::Colour (0xff050607)); g.fillRoundedRectangle (disp, 8); g.setColour (ec.withAlpha (0.4f)); g.drawRoundedRectangle (disp, 8, 1);
            const juce::String n (e + 1); const float fr = val (("tm" + n).toRawUTF8()); const auto lab = echoTimes (e)[juce::roundToInt (val (("t" + n).toRawUTF8()))];
            g.setColour (ec.brighter (0.3f)); g.setFont (font (20, true)); g.drawText (fr >= 20 ? juce::String::fromUTF8 ("LIBRE · ") + msS (fr) : lab, disp, juce::Justification::centred);
            for (auto [s, t] : { std::pair<juce::Slider*, const char*> { tK[e], "DELAY" }, { fbK[e], "FEEDBACK" } })
            { const auto b = s->getBounds().toFloat(); g.setColour (ui::text()); g.setFont (font (13, true)); g.drawText (t, b.withY (b.getBottom() + 2).withHeight (16).expanded (30, 0), juce::Justification::centred); }
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (hpK[e]->getY() - 12, c.getX() + 16, c.getRight() - 16);
            juce::Slider* row[4] = { hpK[e], lpK[e], duK[e], mxK[e] }; const char* rn[4] = { "HPF", "LPF", "DUCK", "MIX" };
            for (int k = 0; k < 4; ++k) { const auto b = row[k]->getBounds().toFloat(); g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (11, true)); g.drawText (rn[k], b.withY (b.getBottom() + 1).withHeight (13).expanded (24, 0), juce::Justification::centred);
                pill (g, juce::Rectangle<float> (b.getCentreX() - 34, b.getBottom() + 15, 68, 19), row[k]->getTextFromValue (row[k]->getValue()), ec, 10.5f); }
        }
        const auto b = bar().toFloat(); g.setColour (juce::Colour (0xff0d0e12)); g.fillRoundedRectangle (b, 12); g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (b, 12, 1);
        g.setColour (ui::text()); g.setFont (font (13, true)); g.drawText ("TONE", juce::Rectangle<float> (b.getX() + 18, b.getY(), 60, b.getHeight()), juce::Justification::centredLeft);
        g.drawText ("DUCKING (TOTAL)", juce::Rectangle<float> (b.getX() + 400, b.getY(), 150, b.getHeight()), juce::Justification::centredLeft);
        pill (g, juce::Rectangle<float> ((float) dkS.getRight() + 8, b.getCentreY() - 11, 64, 22), pct0 (dkS.getValue()), juce::Colour (0xff22d3ee), 11.5f);
        g.setColour (ui::dim()); g.setFont (font (12)); g.drawText ("BPM " + juce::String (bpm(), 1), juce::Rectangle<float> ((float) syncB->getRight() + 12, b.getY(), 120, b.getHeight()), juce::Justification::centredLeft);
        (void) p;
    }
    static float hOf (double a) { return a <= 0 ? 0.f : juce::jlimit (0.f, 1.f, (float) ((20 * std::log10 (a) + 48) / 48)); }
    double window() const { double m = 1.2; for (int e = 0; e < 3; ++e) if (mixOf (e) > 0.002) m = std::max (m, tSec (e) * (fbOf (e) > 0.3 ? 6 : 3)); return std::min (6.0, m * 1.05); }
    float tx (juce::Rectangle<float> r, double t) const { return r.getX() + 40 + (r.getWidth() - 50) * (float) (t / window()); }
    juce::Point<float> firstTap (int e, juce::Rectangle<float> r) const { return { tx (r, tSec (e)), r.getCentreY() - hOf (std::min (1.0, mixOf (e) * 1.6)) * (r.getHeight() / 2 - 22) }; }
    void paintTimeline (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float cy = r.getCentreY(), hh = r.getHeight() / 2 - 22; const double W = window(); const bool ser = val ("serial") > 0.5f;
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine ((int) cy, r.getX() + 40, r.getRight());
        g.setFont (font (10)); g.setColour (ui::dim()); g.drawText ("L", juce::Rectangle<float> (r.getX(), cy - hh, 30, 14), juce::Justification::centred); g.drawText ("R", juce::Rectangle<float> (r.getX(), cy + hh - 14, 30, 14), juce::Justification::centred);
        const double stp = W > 3 ? 0.5 : W > 1.5 ? 0.25 : 0.1;
        for (double t = 0; t <= W + 1e-6; t += stp) { const float x = tx (r, t); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom() - 14); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (juce::String (t, stp < 0.25 ? 1 : 2) + " s", juce::Rectangle<float> (x - 24, r.getBottom() - 14, 48, 14), juce::Justification::centred); }
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (tx (r, 0) - 1.5f, cy - hh, 3, hh * 2, 1.5f);
        for (int e = 0; e < 3; ++e)
        {
            const double m = mixOf (e); if (m < 0.002) continue; const double t = tSec (e), fb = fbOf (e); const auto c = engCol (e);
            for (int n = 1; n < 60; ++n)
            {
                const double tt = t * n; if (tt > W) break; const double a = std::min (1.0, m * 1.6 * std::pow (fb, n - 1)); if (n > 1 && a < 0.004) break; if (e == 0 && n > 1 && fb <= 0) break;
                const float x = tx (r, tt), hgt = hOf (a) * hh; const bool left = e != 1 || (n % 2 == 1), right = e != 1 || (n % 2 == 0);
                g.setColour (c.withAlpha (n == 1 ? 1.f : 0.75f)); if (left) g.fillRoundedRectangle (x - 2.5f + (float) e * 2, cy - hgt, 5, hgt, 2.5f); if (right) g.fillRoundedRectangle (x - 2.5f + (float) e * 2, cy, 5, hgt, 2.5f);
            }
            const auto ft = firstTap (e, r); const bool h = hover == e || drag == e; g.setColour (c); g.fillEllipse (ft.x - (h ? 7.f : 5.f), ft.y - (h ? 7.f : 5.f), h ? 14.f : 10.f, h ? 14.f : 10.f);
            const char* nm[3] = { "SLAP", "STEREO", "LONG" }; g.setFont (font (11, true)); g.setColour (c.brighter (0.2f));
            g.drawText (juce::String (nm[e]) + "  " + msS (t * 1000), juce::Rectangle<float> (ft.x + 9, ft.y - 8 - (float) e * 16, 200, 14), juce::Justification::centredLeft);
        }
        g.setColour (ui::dim()); g.setFont (font (10.5f));
        g.drawText (juce::String::fromUTF8 (ser ? "SERIAL: cada delay alimenta al siguiente  ·  " : "") + juce::String::fromUTF8 ("arrastra el primer eco: tiempo libre · doble clic: volver a la lista"), r.withHeight (14), juce::Justification::centredRight);
    }
    int hitTap (juce::Point<float> p) const { const auto r = graph().reduced (10, 8); for (int e = 2; e >= 0; --e) if (mixOf (e) >= 0.002 && firstTap (e, r).getDistanceFrom (p) < 12) return e; return -1; }
    static const char* tmId (int e) { static const char* I[3] = { "tm1", "tm2", "tm3" }; return I[e]; }
    void graphDown (const juce::MouseEvent& e) override { drag = hitTap (e.position); if (drag >= 0) begin (tmId (drag)); }
    void graphDrag (const juce::MouseEvent& e) override { if (drag < 0) return; const auto r = graph().reduced (10, 8); const double t = (e.position.x - r.getX() - 40) / (r.getWidth() - 50) * window(); setVal (tmId (drag), (float) juce::jlimit (20.0, 2000.0, std::round (t * 1000))); repaint(); }
    void graphUp (const juce::MouseEvent&) override { if (drag >= 0) end (tmId (drag)); drag = -1; repaint(); }
    void graphDouble (const juce::MouseEvent& e) override { const int k = hitTap (e.position); if (k < 0) return; begin (tmId (k)); setVal (tmId (k), 0); end (tmId (k)); repaint(); }
    void graphMove (const juce::MouseEvent& e) override { const int h = graph().contains (e.position) ? hitTap (e.position) : -1; if (h != hover) { hover = h; repaint(); } setMouseCursor (h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
    void tickAdv() override
    {
        const double b = bpm(); const int t = juce::roundToInt (val ("tone")); const bool ser = val ("serial") > 0.5f;
        if (std::abs (b - shownBpm) > 0.05 || t != shownTone || ser != shownSer) { shownBpm = b; shownTone = t; shownSer = ser; syncButtons(); }
    }
    std::unique_ptr<PowerButton> pw[3], dkPw; std::unique_ptr<BA> pwA[3], dkA; juce::Slider dkS; std::unique_ptr<SA> dkSA;
    juce::Slider *tK[3] {}, *fbK[3] {}, *hpK[3] {}, *lpK[3] {}, *duK[3] {}, *mxK[3] {}, *wetK = nullptr, *outK = nullptr; juce::Button* syncB = nullptr;
    juce::OwnedArray<juce::TextButton> arrows, modeB, toneB; int drag = -1, hover = -1, shownTone = -1; double shownBpm = 0; bool shownSer = false;
};

// ================================================================ DUAL COMP · dos equipos de rack (FET arriba, OPTO abajo)
class DualAdv : public AdvWin
{
public:
    DualAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Dual, i, juce::String::fromUTF8 ("DUAL COMP  ·  FET + OPTO"), std::move (c))
    {
        custom = true; hint = juce::String::fromUTF8 ("La señal pasa primero por el FET y luego por el OPTO · los VU marcan cuánto baja cada uno");
        fetOn = &mkBtn ("fOn", "ON", col, 1); input = &mk ("fIn", col, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        atk = &mk ("fAtk", col, [] (double v) { return v < 1 ? juce::String (juce::roundToInt (v * 1000)) + juce::String::fromUTF8 (" µs") : juce::String (v, 1) + " ms"; });
        rel = &mk ("fRel", col, [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000, 2) + " s"; });
        for (auto* s : { input, atk, rel }) s->getProperties().set ("hw", 1);
        const char* rn[5] = { "4", "8", "12", "20", "ALL" };
        for (int k = 0; k < 5; ++k) { auto* b = ratio.add (new juce::TextButton (rn[k])); addAndMakeVisible (b); b->getProperties().set ("hw", 1); b->getProperties().set ("col", (juce::int64) col.getARGB());
            b->onClick = [this, k] { begin ("fRat"); setVal ("fRat", (float) k); end ("fRat"); }; }
        optoOn = &mkBtn ("oOn", "ON", juce::Colour (0xffe0412f), 2); peak = &mk ("oPk", juce::Colour (0xffe0412f), [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        emph = &mk ("oEmp", juce::Colour (0xffe0412f), [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
        for (auto* s : { peak, emph }) s->getProperties().set ("hw", 2);
        for (int k = 0; k < 2; ++k) { auto* b = mode.add (new juce::TextButton (k ? "LIMIT" : "COMPRESS")); addAndMakeVisible (b); b->getProperties().set ("hw", 2); b->getProperties().set ("col", (juce::int64) 0xffe0412f);
            b->onClick = [this, k] { begin ("oLim"); setVal ("oLim", (float) k); end ("oLim"); }; }
        mix = &mk ("amt", col, pct0); sc = &mk ("scHp", col, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v) + " Hz"; });
        out = &mk ("out", col, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        for (auto* s : { mix, sc, out }) s->getProperties().set ("hw", 1);
        makeup = &mkBtn ("mkOn", "AUTO MAKEUP", col, 1);
    }

private:
    juce::Rectangle<int> unit (int k) const
    {
        const auto p = panel(); const int top = p.getY() + 64, avail = p.getBottom() - 16 - top - 24, h1 = juce::jmin (230, (avail - 110) / 2);
        return k == 0 ? juce::Rectangle<int> (p.getX() + 30, top, p.getWidth() - 60, h1) : k == 1 ? juce::Rectangle<int> (p.getX() + 30, top + h1 + 12, p.getWidth() - 60, h1)
                      : juce::Rectangle<int> (p.getX() + 30, top + 2 * h1 + 24, p.getWidth() - 60, juce::jmin (110, p.getBottom() - 16 - (top + 2 * h1 + 24)));
    }
    juce::Rectangle<float> vu (int k) const
    {
        const auto u = unit (k).toFloat(); const float h = u.getHeight() - 56, w = h * 1.75f;
        return k == 0 ? juce::Rectangle<float> (u.getRight() - kEar - 30 - w, u.getY() + 38, w, h) : juce::Rectangle<float> (u.getCentreX() - w / 2, u.getY() + 38, w, h);
    }
    void layoutCustom() override
    {
        { const auto u = unit (0); const int y = u.getY() + 40, h = u.getHeight() - 60, big = juce::jmin (h - 10, 150);
          fetOn->setBounds (u.getX() + kEar + 22, y + h / 2 - 16, 70, 32);
          input->setBounds (u.getX() + kEar + 120, y + (h - big) / 2 - 6, big, big);
          const int md = juce::jmin (h - 40, 96), x0 = input->getRight() + 30, x1 = (int) vu (0).getX() - 40, step = (x1 - x0) / 3;
          atk->setBounds (x0 + step / 2 - md / 2, y + (h - md) / 2 - 10, md, md); rel->setBounds (x0 + step + step / 2 - md / 2, y + (h - md) / 2 - 10, md, md);
          const int bw = 78, bh = juce::jmin (26, (h - 8) / 5), rx = x0 + 2 * step + step / 2 - bw / 2; for (int k = 0; k < 5; ++k) ratio[k]->setBounds (rx, y + (h - bh * 5 - 16) / 2 + k * (bh + 4), bw, bh); }
        { const auto u = unit (1); const int y = u.getY() + 40, h = u.getHeight() - 60, big = juce::jmin (h - 10, 150); const auto v = vu (1);
          optoOn->setBounds (u.getX() + kEar + 22, y + 10, 70, 32);
          for (int k = 0; k < 2; ++k) mode[k]->setBounds (u.getX() + kEar + 22, y + 56 + k * 34, 120, 28);
          emph->setBounds ((int) v.getX() - 130, y + (h - 90) / 2 - 8, 90, 90);
          peak->setBounds ((int) v.getRight() + 50, y + (h - big) / 2 - 6, big, big); }
        { const auto u = unit (2); const int s = juce::jmin (64, u.getHeight() - 44), y = u.getY() + 30; const int x0 = u.getX() + kEar + 140;
          mix->setBounds (x0, y, s, s); sc->setBounds (x0 + 170, y, s, s); out->setBounds (x0 + 340, y, s, s); makeup->setBounds (x0 + 520, y + s / 2 - 14, 150, 28); }
    }
    void paintCustom (juce::Graphics& g) override
    {
        faceplate (g, unit (0).toFloat(), Black, juce::String::fromUTF8 ("DONATELLO  ·  FET LIMITING AMPLIFIER"));
        faceplate (g, unit (1).toFloat(), Silver, juce::String::fromUTF8 ("DONATELLO  ·  OPTICAL LEVELING AMPLIFIER"));
        faceplate (g, unit (2).toFloat(), Black, "GENERAL");
        auto engr = [&] (juce::Slider* s, const char* t, bool lt, bool scale)
        {
            const auto b = s->getBounds().toFloat(); g.setColour (lt ? juce::Colour (0xff1b1c1f) : juce::Colours::white.withAlpha (0.88f)); g.setFont (font (juce::jlimit (10.f, 13.f, b.getWidth() * 0.1f), true));
            g.drawText (t, b.withY (b.getBottom() - 2).withHeight (16).expanded (40, 0), juce::Justification::centred);
            const auto vr = juce::Rectangle<float> (b.getCentreX() - 36, b.getBottom() + 15, 72, 16); g.setColour (juce::Colour (0xff050506).withAlpha (0.85f)); g.fillRoundedRectangle (vr, 3);
            g.setColour (lt ? juce::Colour (0xffff8a70) : col.brighter (0.5f)); g.setFont (font (10.5f)); g.drawText (s->getTextFromValue (s->getValue()), vr, juce::Justification::centred);
            if (scale)
            {   // números de la escala alrededor de las perillas grandes
                g.setColour (lt ? juce::Colour (0xff1b1c1f) : juce::Colours::white.withAlpha (0.6f)); g.setFont (font (9.5f));
                const auto c = b.getCentre(); const float r = b.getWidth() / 2 + 8; const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
                for (int k = 0; k <= 4; ++k) { const float a = a0 + (a1 - a0) * (float) k / 4; const double v = s->proportionOfLengthToValue (k / 4.0);
                    g.drawText (juce::String (juce::roundToInt (v)), juce::Rectangle<float> (c.x + r * std::sin (a) - 14, c.y - r * std::cos (a) - 7, 28, 14), juce::Justification::centred); }
            }
        };
        engr (input, "INPUT", false, true); engr (atk, "ATTACK", false, false); engr (rel, "RELEASE", false, false);
        { const auto r0 = ratio[0]->getBounds(); g.setColour (juce::Colours::white.withAlpha (0.88f)); g.setFont (font (11, true)); g.drawText ("RATIO", r0.getX(), r0.getY() - 18, r0.getWidth(), 14, juce::Justification::centred); }
        engr (peak, "PEAK REDUCTION", true, true); engr (emph, "EMPHASIS", true, false);
        engr (mix, "MIX", false, false); engr (sc, "SC HPF", false, false); engr (out, "OUTPUT", false, false);
        drawVU (g, vu (0), fv, "FET"); drawVU (g, vu (1), ov, "OPTO");
    }
    // VU de aguja con escala real: en reposo marca 0 (a la derecha) y cae hacia la izquierda según cuánto comprime
    void drawVU (juce::Graphics& g, juce::Rectangle<float> r, float gr, const char* who)
    {
        { juce::Path sh; sh.addRoundedRectangle (r, 6); juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 10, { 0, 3 }).drawForPath (g, sh); }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2c30), 0, r.getY(), juce::Colour (0xff0c0c0e), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 6);
        const auto face = r.reduced (7); g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbf0c8), face.getCentreX(), face.getY(), juce::Colour (0xffe2c98a), face.getCentreX(), face.getBottom(), false)); g.fillRoundedRectangle (face, 3);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (face.toNearestInt());
          g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff6dc).withAlpha (0.9f), face.getCentreX(), face.getY() + face.getHeight() * 0.3f, juce::Colours::transparentWhite, face.getX(), face.getBottom(), true)); g.fillRect (face);   // luz de fondo
          const juce::Point<float> pv (face.getCentreX(), face.getBottom() + face.getHeight() * 0.42f); const float R = face.getHeight() * 1.22f, a0 = -0.74f, a1 = 0.74f;
          static const float dbs[11] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 }, fr[11] = { 0, 0.22f, 0.33f, 0.43f, 0.56f, 0.63f, 0.71f, 0.78f, 0.85f, 0.92f, 1.0f };
          auto angOf = [&] (float db) { if (db <= dbs[0]) return a0; for (int k = 1; k < 11; ++k) if (db <= dbs[k]) { const float t = (db - dbs[k - 1]) / (dbs[k] - dbs[k - 1]); return a0 + (a1 - a0) * (fr[k - 1] + (fr[k] - fr[k - 1]) * t); } return a1; };
          { juce::Path arc; arc.addCentredArc (pv.x, pv.y, R * 0.8f, R * 0.8f, 0, a0, angOf (0), true); g.setColour (juce::Colour (0xff2a2418)); g.strokePath (arc, juce::PathStrokeType (1.4f));
            juce::Path red; red.addCentredArc (pv.x, pv.y, R * 0.8f, R * 0.8f, 0, angOf (0), a1, true); g.setColour (juce::Colour (0xffc0261c)); g.strokePath (red, juce::PathStrokeType (4.f)); }
          g.setFont (font (juce::jmax (10.f, face.getHeight() * 0.085f), true));
          for (int k = 0; k < 11; ++k)
          {
              const float a = angOf (dbs[k]); const bool major = k != 5 && k != 9; g.setColour (dbs[k] > 0 ? juce::Colour (0xffc0261c) : juce::Colour (0xff2a2418));
              g.drawLine (pv.x + R * 0.8f * std::sin (a), pv.y - R * 0.8f * std::cos (a), pv.x + R * (major ? 0.9f : 0.86f) * std::sin (a), pv.y - R * (major ? 0.9f : 0.86f) * std::cos (a), major ? 1.6f : 1.1f);
              if (major) g.drawText (juce::String (std::abs ((int) dbs[k])), juce::Rectangle<float> (pv.x + R * 0.99f * std::sin (a) - 14, pv.y - R * 0.99f * std::cos (a) - 8, 28, 16), juce::Justification::centred);
          }
          g.setColour (juce::Colour (0xff2a2418)); g.setFont (font (face.getHeight() * 0.16f, true)); g.drawText ("VU", juce::Rectangle<float> (face.getX() + 12, face.getBottom() - face.getHeight() * 0.3f, face.getWidth() * 0.25f, face.getHeight() * 0.22f), juce::Justification::centredLeft);
          g.setFont (font (juce::jmax (9.f, face.getHeight() * 0.07f), true)); g.drawFittedText (juce::String (who) + juce::String::fromUTF8 ("\nREDUCCIÓN dB"), juce::Rectangle<float> (face.getRight() - face.getWidth() * 0.34f - 10, face.getBottom() - face.getHeight() * 0.32f, face.getWidth() * 0.34f, face.getHeight() * 0.28f).toNearestInt(), juce::Justification::centredRight, 2, 1.f);
          g.setColour (juce::Colour (0xffc0261c)); g.setFont (font (juce::jmax (9.f, face.getHeight() * 0.07f), true)); g.drawText ("-", juce::Rectangle<float> (face.getX() + 6, face.getY() + 6, 14, 14), juce::Justification::centred); g.drawText ("+", juce::Rectangle<float> (face.getRight() - 20, face.getY() + 6, 14, 14), juce::Justification::centred);
          const float a = angOf (-gr);   // aguja
          g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawLine (pv.x + 3, pv.y, pv.x + 3 + R * 0.95f * std::sin (a), pv.y - R * 0.95f * std::cos (a), 2.f);
          g.setColour (juce::Colour (0xff1a1a1a)); g.drawLine (pv.x, pv.y, pv.x + R * 0.95f * std::sin (a), pv.y - R * 0.95f * std::cos (a), 1.6f);
          g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.4f), 0, face.getY(), juce::Colours::transparentWhite, 0, face.getY() + face.getHeight() * 0.45f, false)); g.fillRect (face);   // cristal
        }
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (face, 3, 1.2f);
        // lectura digital debajo del VU
        g.setColour (juce::Colour (0xff050506)); const auto rd = juce::Rectangle<float> (r.getCentreX() - 46, r.getBottom() + 3, 92, 16); g.fillRoundedRectangle (rd, 3);
        g.setColour (juce::Colour (0xffffb35c)); g.setFont (font (11, true)); g.drawText ("-" + juce::String (gr, 1) + " dB", rd, juce::Justification::centred);
    }
    void tickAdv() override
    {
        const float a = proc.grFet[inst].load(), b = proc.grOpto[inst].load(); fv += (a - fv) * (a > fv ? 0.5f : 0.15f); ov += (b - ov) * (b > ov ? 0.35f : 0.1f);   // balística de aguja
        const int r = juce::roundToInt (val ("fRat")); for (int k = 0; k < 5; ++k) ratio[k]->setToggleState (k == r, juce::dontSendNotification);
        const int m = val ("oLim") > 0.5f ? 1 : 0; for (int k = 0; k < 2; ++k) mode[k]->setToggleState (k == m, juce::dontSendNotification);
        repaint (vu (0).expanded (4, 24).toNearestInt()); repaint (vu (1).expanded (4, 24).toNearestInt());
    }
    juce::Button *fetOn = nullptr, *optoOn = nullptr, *makeup = nullptr; juce::Slider *input = nullptr, *atk = nullptr, *rel = nullptr, *peak = nullptr, *emph = nullptr, *mix = nullptr, *sc = nullptr, *out = nullptr;
    juce::OwnedArray<juce::TextButton> ratio, mode; float fv = 0, ov = 0;
};

// ================================================================ SILK (de-esser)
class SilkAdv : public AdvWin
{
public:
    SilkAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Silk, i, juce::String::fromUTF8 ("SILK  ·  DE-ESSER AVANZADO"), std::move (c))
    {
        hint = juce::String::fromUTF8 ("Arrastra la banda para elegir la frecuencia · la curva muestra cuánto se baja ahora mismo");
        const int d = section (juce::String::fromUTF8 ("DETECCIÓN"), 3, Silver), y = section (juce::String::fromUTF8 ("DINÁMICA"), 5, Silver), m = section ("MODO MUTE S", 2, Silver);
        knob (d, "freq", "FREQ", [] (double v) { return hzS (v); }); knob (d, "thr", "THRESHOLD", [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true);
        knob (d, "bw", "ANCHO", [] (double v) { return juce::String::fromUTF8 ("×") + juce::String (v, 2); });
        knob (y, "amt", "AMOUNT", pct0); knob (y, "rng", "RANGE", [] (double v) { return v < 0 ? juce::String ("AUTO") : juce::String (v, 1) + " dB"; });
        knob (y, "atk", "ATTACK", [] (double v) { return juce::String (v, 2) + " ms"; }); knob (y, "rel", "RELEASE", [] (double v) { return juce::String (v, v < 100 ? 1 : 0) + " ms"; });
        toggle (y, "wide", "WIDE");
        knob (m, "mix", "S MIX", pct0); knob (m, "hold", "HOLD", [] (double v) { return juce::String (v, 1) + " ms"; });
        hist.assign (180, 0.f);
    }

private:
    void tickAdv() override { const float g = proc.grSilk[inst].load(); gr = g > gr ? g : std::max (g, gr - 0.5f); hist.erase (hist.begin()); hist.push_back (gr); repaint (graph().toNearestInt()); }
    static float sx (juce::Rectangle<float> r, double f) { return r.getX() + r.getWidth() * (float) (std::log (f / 500) / std::log (40.0)); }   // 500 Hz … 20 kHz
    float dbY (juce::Rectangle<float> r, double db) const { return r.getY() + 10 + (r.getHeight() - 26) * (float) juce::jlimit (0.0, 1.0, -db / 24.0); }
    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto top = r.withTrimmedBottom (r.getHeight() * 0.32f), bot = r.withTrimmedTop (r.getHeight() * 0.72f);
        g.setFont (font (10)); for (double f : { 1000.0, 2000.0, 3000.0, 5000.0, 7000.0, 10000.0, 15000.0 }) { const float x = sx (top, f); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) x, top.getY(), top.getBottom());
            g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (hzS (f), juce::Rectangle<float> (x - 20, top.getBottom() - 14, 40, 14), juce::Justification::centred); }
        for (int db : { 0, -6, -12, -18 }) { const float y = dbY (top, db); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawHorizontalLine ((int) y, top.getX(), top.getRight()); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (juce::String (db) + " dB", juce::Rectangle<float> (top.getRight() - 46, y - 13, 44, 12), juce::Justification::right); }
        const double fs = 48000, f0 = val ("freq"), q = dn::Silk::qFor (f0) / val ("bw"); const auto bp = dn::makeBiquad (dn::BqType::BandPass, f0, fs, q, 0);
        const double gnow = std::pow (10.0, -gr / 20.0), shown = val ("mode") > 0.5f ? 1.0 : juce::jmin (gnow, std::pow (10.0, -(val ("rng") < 0 ? 12.0 : val ("rng")) / 20.0));
        auto curve = [&] (double gl) { juce::Path p; for (int i = 0; i <= 200; ++i) { const double f = 500 * std::pow (40.0, i / 200.0); double db;
                if (val ("wide") > 0.5f) db = 20 * std::log10 (gl); else { const double m = std::pow (10.0, dn::biquadMagDb (bp, f, fs) / 20); db = 20 * std::log10 (std::max (1e-3, 1 - (1 - gl) * m)); }
                const float x = sx (top, f), y = dbY (top, db); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); } return p; };
        juce::Path maxC = curve (shown), now = curve (gnow); const float dash[2] = { 5, 4 }; juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, maxC, dash, 2); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillPath (d);
        glowStroke (g, now, juce::Colour (0xffec4899), 2.4f, 14);
        const float xs = sx (top, f0); g.setColour (juce::Colours::white.withAlpha (hover || drag ? 0.9f : 0.6f)); g.drawVerticalLine ((int) xs, top.getY() + 18, top.getBottom() - 14);
        g.setColour (juce::Colours::white); g.fillEllipse (xs - 6, top.getY() + 12, 12, 12); g.setFont (font (11, true)); g.drawText (hzS (f0) + " Hz", juce::Rectangle<float> (xs + 10, top.getY() + 11, 80, 14), juce::Justification::left);
        // historial de reducción
        g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (bot, 6);
        juce::Path h; for (size_t i = 0; i < hist.size(); ++i) { const float x = bot.getX() + bot.getWidth() * (float) i / (float) (hist.size() - 1), y = bot.getY() + 4 + (bot.getHeight() - 8) * juce::jlimit (0.f, 1.f, hist[i] / 18.f); i ? h.lineTo (x, y) : h.startNewSubPath (x, y); }
        glowStroke (g, h, juce::Colour (0xffec4899), 1.8f, 8);
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String::fromUTF8 ("REDUCCIÓN  -") + juce::String (gr, 1) + " dB", bot.reduced (8, 4), juce::Justification::topRight);
    }
    void graphDown (const juce::MouseEvent& e) override { const auto r = graph().reduced (10, 8); if (e.position.y < r.getY() + r.getHeight() * 0.68f) { drag = true; begin ("freq"); graphDrag (e); } }
    void graphDrag (const juce::MouseEvent& e) override { if (! drag) return; const auto r = graph().reduced (10, 8); setVal ("freq", (float) juce::jlimit (2000.0, 12000.0, 500 * std::pow (40.0, juce::jlimit (0.0, 1.0, (double) ((e.position.x - r.getX()) / r.getWidth()))))); repaint(); }
    void graphUp (const juce::MouseEvent&) override { if (drag) end ("freq"); drag = false; }
    void graphMove (const juce::MouseEvent& e) override { const auto r = graph().reduced (10, 8); const bool h = graph().contains (e.position) && std::abs (e.position.x - sx (r, val ("freq"))) < 14; if (h != hover) { hover = h; repaint(); } setMouseCursor (h ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
    std::vector<float> hist; float gr = 0; bool drag = false, hover = false;
};

inline std::unique_ptr<juce::Component> makeAdvanced (DonatelloRackProcessor& p, Type t, int inst, std::function<void()> close)
{
    switch (t)
    {
        case Type::Triple: return std::make_unique<TripleAdv> (p, inst, std::move (close));
        case Type::Echo:   return std::make_unique<EchoAdv> (p, inst, std::move (close));
        case Type::Dual:   return std::make_unique<DualAdv> (p, inst, std::move (close));
        case Type::Silk:   return std::make_unique<SilkAdv> (p, inst, std::move (close));
        default:           return nullptr;
    }
}

} // namespace ui
