// Ventanas AVANZADAS a pantalla completa (se abren con el botón AVANZADO de cada tarjeta)
//  · TRIPLE SPACE: estilo Pro-R — curva de tiempo de decaimiento por frecuencia (arrastrable) + EQ posterior
//  · ECHOLOGY: estilo H-Delay — línea de tiempo de los ecos (arrastrar el primer eco = tiempo libre) + controles por motor
//  · DUAL COMP: FET (input, ratio, attack, release) + OPTO (peak reduction, limit, gain) con historial de reducción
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
        closeB.setComponentID ("close");
        closeB.setButtonText ("X"); closeB.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (closeB);
        startTimerHz (30);
    }

    // ---- construcción de la franja de controles
    // finish: 0 panel negro anodizado · 1 aluminio plateado · 2 azul anodizado
    enum Finish { Black = 0, Silver = 1, Navy = 2, Cream = 3 };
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
        const juce::Colour top = finish == Cream ? juce::Colour (0xfff1eee6) : finish == Silver ? juce::Colour (0xffd9dbdf) : finish == Navy ? juce::Colour (0xff1f3550) : juce::Colour (0xff2a2c31),
                           bot = finish == Cream ? juce::Colour (0xffd8d2c3) : finish == Silver ? juce::Colour (0xff9ea2a9) : finish == Navy ? juce::Colour (0xff0f1c2c) : juce::Colour (0xff111215);
        { juce::Path sh; sh.addRoundedRectangle (box, 4); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, sh); }
        g.setGradientFill (juce::ColourGradient (top, 0, box.getY(), bot, 0, box.getBottom(), false)); g.fillRoundedRectangle (box, 4);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (box.toNearestInt()); juce::Random rnd (17);   // cepillado
          for (float y = box.getY(); y < box.getBottom(); y += 1.5f) { g.setColour (juce::Colours::white.withAlpha (rnd.nextFloat() * (finish == Silver ? 0.12f : finish == Cream ? 0.05f : 0.035f))); g.drawHorizontalLine ((int) y, box.getX(), box.getRight()); } }
        g.setColour (juce::Colours::white.withAlpha (finish == Silver || finish == Cream ? 0.6f : 0.14f)); g.drawLine (box.getX() + 2, box.getY() + 1, box.getRight() - 2, box.getY() + 1, 1.f);
        g.setColour (juce::Colours::black.withAlpha (0.65f)); g.drawRoundedRectangle (box, 4, 1.f);
        // orejas del rack
        for (int side = 0; side < 2; ++side)
        {
            const juce::Rectangle<float> ear (side ? box.getRight() - kEar : box.getX(), box.getY(), kEar, box.getHeight());
            g.setColour (juce::Colours::black.withAlpha (finish == Silver || finish == Cream ? 0.1f : 0.3f)); g.fillRect (ear);
            g.setColour (juce::Colours::black.withAlpha (0.4f)); g.drawVerticalLine ((int) (side ? ear.getX() : ear.getRight()), box.getY() + 3, box.getBottom() - 3);
            for (float yy : { box.getY() + 16, box.getBottom() - 16 })
            { const juce::Rectangle<float> slot (ear.getCentreX() - 3.5f, yy - 6, 7, 12); g.setColour (juce::Colour (0xff050506)); g.fillRoundedRectangle (slot, 3.5f); screw (g, slot.getCentre(), 3.4f); }
        }
        // nombre grabado (con su sombra) y una línea fina
        auto tr = box.reduced (kEar + 8, 0).withHeight (24).translated (0, 3); const bool lt = finish == Silver || finish == Cream;
        if (finish == Cream) tr = juce::Rectangle<float> (box.getX() + kEar + 22, box.getY() + 8, 420, 22);   // equipos clásicos: el nombre a la izquierda, como una placa
        if (finish == Cream) { g.setColour (juce::Colour (0xff9a2a20)); g.setFont (font (12.5f, true)); g.drawText (name, tr, juce::Justification::centredLeft); g.drawLine (tr.getX(), tr.getBottom() + 2, tr.getX() + 300, tr.getBottom() + 2, 1.2f); return; }
        spacedText (g, name, tr.translated (0, 1), 10.5f, 2.f, lt ? juce::Colours::white.withAlpha (0.7f) : juce::Colours::black.withAlpha (0.8f), true);
        spacedText (g, name, tr, 10.5f, 2.f, finish == Cream ? juce::Colour (0xff9a2a20) : lt ? juce::Colour (0xff1b1c1f) : col.brighter (0.35f), true);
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
    static juce::String msS (double v) { return v < 1000 ? (v < 10 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms" : juce::String (v / 1000.0, 2) + " s"; }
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
    TripleAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Triple, i, juce::String::fromUTF8 ("SPACE  ·  3 REVERBS"), std::move (c))
    {
        custom = true; hint = juce::String::fromUTF8 ("EQ: click adds a band · drag · wheel: width · double-click: remove · right-click: type");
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
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText ("ALL LAYERS", juce::Rectangle<int> (mxr.getX() - 20, mxr.getBottom() + 8, otr.getRight() - mxr.getX() + 40, 14), juce::Justification::centred);
        // ---- capas
        const char* nm[3] = { "ROOM", "PLATE", "HALL" }; const char* sub[3] = { "Short & natural", "Bright & dense", "Big & enveloping" };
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
        const char* gn[5] = { "DECAY (ALL)", "PRE-DELAY", "DUCK", "RELEASE", "WIDTH" };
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
        g.setColour (ui::dim()); g.setFont (font (11, true)); g.drawText ("REVERB EQ", r.withHeight (14), juce::Justification::topRight);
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
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, nm[i], true, i == t); m.addSeparator(); m.addItem (10, "Remove band");
        juce::Component::SafePointer<TripleAdv> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, k] (int r) { if (safe == nullptr || r == 0) return; auto* s = safe.getComponent();
            const auto id = r == 10 ? s->bid (k, "on") : s->bid (k, "t"); s->begin (id.toRawUTF8()); s->setVal (id.toRawUTF8(), r == 10 ? 0.f : (float) (r - 1)); s->end (id.toRawUTF8()); s->repaint(); });
    }
    juce::Slider *mixK = nullptr, *outK = nullptr, *lvl[3] {}, *dec[3] {}, *pre[3] {}, *sz[3] {}, *gen[5] {};
    std::unique_ptr<PowerButton> pw[3]; std::unique_ptr<BA> pwA[3];
    int drag = -1, hover = -1; bool ends = false;
};

// ================================================================ DIMENSION X (Triple H-Delay Stereo · Hardware Rack UI)
// Tres unidades idénticas (SLAPBACK azul · STEREO morado · LONG amarillo/oro), modeladas 1 a 1 sobre H-Delay Stereo
// + BLUR (difusión), AUTO PAN, DUCKING (TOTAL), PARALLEL/SERIAL y medidor estéreo L/R.
class DelayAdv : public AdvWin
{
public:
    DelayAdv (DonatelloRackProcessor& p, int i, std::function<void()> c)
        : AdvWin (p, Type::Delay, i, {}, std::move (c))
    {
        custom = true;
        setLookAndFeel (&dimLnf);

        // Perillas principales (4: DELAY · FEEDBACK · DRY/WET rojas + OUT crema)
        auto mkK = [&] (int capKind, juce::Colour ptrCol)
        {
            auto* s = new juce::Slider();
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            s->setVelocityBasedMode (false);
            s->setMouseDragSensitivity (210);
            s->getProperties().set ("dimCap", capKind);
            s->getProperties().set ("dimPtr", (juce::int64) ptrCol.getARGB());
            s->onValueChange = [this] { repaint(); };
            addAndMakeVisible (s);
            return s;
        };

        fbK.reset    (mkK (1, juce::Colours::white));
        mixK.reset   (mkK (1, juce::Colours::white));
        outK.reset   (mkK (2, juce::Colour (0xff191a1d)));

        // Perillas FX inferiores (negras moleteadas con puntero de color por bloque)
        modDepK.reset  (mkK (0, juce::Colour (0xffa855f7)));
        modRateK.reset (mkK (0, juce::Colour (0xffa855f7)));
        hpK.reset      (mkK (0, juce::Colour (0xff38bdf8)));
        lpK.reset      (mkK (0, juce::Colour (0xff38bdf8)));
        blurK.reset    (mkK (0, juce::Colour (0xffe5e7eb)));
        panAmtK.reset  (mkK (0, juce::Colour (0xfff59e0b)));
        panRateK.reset (mkK (0, juce::Colour (0xfff59e0b)));

        // OUT global
        outA = std::make_unique<SA> (proc.apvts, pid (T, inst, "out"), *outK);
        if (auto* q = proc.param (T, inst, "out")) outK->setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));

        // Filter LINK: ancla la posición normalizada al iniciar el arrastre para girar en espejo 1:1 sin desfase
        auto anchorFilters = [this]
        {
            linkAnchorHp = hpK->valueToProportionOfLength (hpK->getValue());
            linkAnchorLp = lpK->valueToProportionOfLength (lpK->getValue());
            linkDragActive = true;
        };
        hpK->onDragStart   = anchorFilters;
        lpK->onDragStart   = anchorFilters;
        hpK->onDragEnd     = [this] { linkDragActive = false; };
        lpK->onDragEnd     = [this] { linkDragActive = false; };
        hpK->onValueChange = [this] { onFilterMoved (true);  repaint(); };
        lpK->onValueChange = [this] { onFilterMoved (false); repaint(); };

        // Fader horizontal de DUCKING (TOTAL)
        dkS.setSliderStyle (juce::Slider::LinearHorizontal);
        dkS.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        dkS.getProperties().set ("dimFader", true);
        addAndMakeVisible (dkS);
        dkSA = std::make_unique<SA> (proc.apvts, pid (T, inst, "dk"), dkS);
        dkS.onValueChange = [this] { repaint(); };

        // Inicializa pestaña guardada
        activeTab = juce::jlimit (0, 2, juce::roundToInt (val ("tab")));
        rebindUnit();
    }

    ~DelayAdv() override
    {
        setLookAndFeel (nullptr);
    }

private:
    // ---------------- LookAndFeel exclusivo para perillas moleteadas y fader metálico de DIMENSION X
    struct DimLnf : public juce::LookAndFeel_V4
    {
        bool darkInk = false;   // true en la placa amarilla/oro

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float a0, float a1, juce::Slider& s) override
        {
            const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const auto c = b.getCentre();
            const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
            const float rKnob = R * 0.78f;
            const float rTickIn = R * 0.86f, rTickOut = R * 0.99f;
            const int capKind = (int) s.getProperties().getWithDefault ("dimCap", 0);
            const juce::Colour ptrCol ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("dimPtr", (juce::int64) 0xffffffff));
            const juce::Colour tickCol = darkInk ? juce::Colour (0xff1a1712).withAlpha (0.85f) : juce::Colours::white.withAlpha (0.85f);

            // Escala serigrafiada alrededor (11 marcas radiales)
            for (int k = 0; k <= 10; ++k)
            {
                const float a = a0 + (a1 - a0) * (float) k / 10.f;
                const bool major = (k == 0 || k == 5 || k == 10);
                const float r0 = major ? rTickIn - 1.f : rTickIn + 1.2f;
                const float r1 = major ? rTickOut : rTickOut - 1.5f;
                g.setColour (major ? tickCol : tickCol.withAlpha (0.55f));
                g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a),
                            c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), major ? 1.6f : 1.1f);
            }

            // Sombra de contacto realista
            g.setColour (juce::Colours::black.withAlpha (0.52f));
            g.fillEllipse (c.x - rKnob + 1.5f, c.y - rKnob + 4.f, rKnob * 2.f, rKnob * 2.f);

            // Falda negra moleteada (knurled fluted aluminum/bakelite)
            const int flutes = 20;
            juce::Path skirt;
            for (int k = 0; k < flutes * 2; ++k)
            {
                const float a = (float) k * juce::MathConstants<float>::pi / (float) flutes;
                const float rr = (k % 2 == 0) ? rKnob : rKnob * 0.91f;
                const float px = c.x + rr * std::cos (a), py = c.y + rr * std::sin (a);
                if (k == 0) skirt.startNewSubPath (px, py); else skirt.lineTo (px, py);
            }
            skirt.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35383e), c.x - rKnob * 0.5f, c.y - rKnob * 0.6f,
                                                     juce::Colour (0xff0e0f12), c.x + rKnob * 0.5f, c.y + rKnob * 0.8f, false));
            g.fillPath (skirt);
            g.setColour (juce::Colours::black.withAlpha (0.85f));
            g.strokePath (skirt, juce::PathStrokeType (1.f));

            // Tapa superior satinada mate (cero plástico brillante)
            const float rCap = rKnob * (capKind == 0 ? 0.76f : 0.79f);
            juce::Colour topC, botC;
            if (capKind == 1)      { topC = juce::Colour (0xffdd2e26); botC = juce::Colour (0xffa81a15); }   // rojo mate H-Delay
            else if (capKind == 2) { topC = juce::Colour (0xffebe3cd); botC = juce::Colour (0xffc9bea0); }   // crema vintage OUT
            else                   { topC = juce::Colour (0xff2c2f36); botC = juce::Colour (0xff15171b); }   // negro satinado FX

            g.setGradientFill (juce::ColourGradient (topC, c.x - rCap * 0.35f, c.y - rCap * 0.6f,
                                                     botC, c.x + rCap * 0.45f, c.y + rCap * 0.7f, false));
            g.fillEllipse (c.x - rCap, c.y - rCap, rCap * 2.f, rCap * 2.f);

            // Bisel mate sutil de la tapa
            g.setColour (juce::Colours::white.withAlpha (capKind == 2 ? 0.45f : 0.16f));
            g.drawEllipse (c.x - rCap + 0.8f, c.y - rCap + 0.8f, rCap * 2.f - 1.6f, rCap * 2.f - 1.6f, 0.9f);
            g.setColour (juce::Colours::black.withAlpha (0.65f));
            g.drawEllipse (c.x - rCap, c.y - rCap, rCap * 2.f, rCap * 2.f, 1.1f);

            // Línea puntero nítida
            const float ang = a0 + (a1 - a0) * pos;
            const float rP0 = rCap * 0.18f, rP1 = rCap * 0.92f;
            g.setColour (ptrCol);
            g.drawLine (c.x + rP0 * std::sin (ang), c.y - rP0 * std::cos (ang),
                        c.x + rP1 * std::sin (ang), c.y - rP1 * std::cos (ang), capKind == 0 ? 2.2f : 2.6f);
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float, float, const juce::Slider::SliderStyle, juce::Slider&) override
        {
            const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const float cy = r.getCentreY() - 3.f;
            const float x0 = r.getX() + 10.f, x1 = r.getRight() - 10.f;
            // Ranura metálica empotrada
            g.setColour (juce::Colour (0xff07080a));
            g.fillRoundedRectangle (x0, cy - 3.f, x1 - x0, 6.f, 3.f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.drawHorizontalLine ((int) (cy + 3.5f), x0 + 2.f, x1 - 2.f);
            // Marcas de escala debajo
            for (int k = 0; k <= 10; ++k)
            {
                const float tx = x0 + (x1 - x0) * (float) k / 10.f;
                g.setColour (juce::Colours::white.withAlpha (k % 5 == 0 ? 0.55f : 0.25f));
                g.drawVerticalLine ((int) tx, cy + 7.f, cy + (k % 5 == 0 ? 12.f : 10.5f));
            }
            // Cabezal del fader en aluminio cepillado
            const float kx = juce::jlimit (x0, x1, pos);
            const juce::Rectangle<float> cap (kx - 7.5f, cy - 10.f, 15.f, 20.f);
            g.setColour (juce::Colours::black.withAlpha (0.65f));
            g.fillRoundedRectangle (cap.translated (1.5f, 2.f), 2.5f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe0e2e6), cap.getX(), cap.getY(),
                                                     juce::Colour (0xff8a8e96), cap.getRight(), cap.getBottom(), false));
            g.fillRoundedRectangle (cap, 2.5f);
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.drawRoundedRectangle (cap, 2.5f, 1.f);
            g.setColour (juce::Colour (0xff1c1e22));
            g.drawVerticalLine ((int) cap.getCentreX(), cap.getY() + 3.f, cap.getBottom() - 3.f);
        }
    } dimLnf;

    // ---------------- Helpers de parámetros y estado
    static const char* uPre (int u) { static const char* p[3] = { "a_", "b_", "c_" }; return p[juce::jlimit (0, 2, u)]; }
    static const char* uName (int u) { static const char* n[3] = { "SLAPBACK", "STEREO", "LONG" }; return n[juce::jlimit (0, 2, u)]; }
    static juce::Colour uLed (int u) { static const juce::uint32 c[3] = { 0xff38bdf8, 0xffa855f7, 0xfff5b528 }; return juce::Colour (c[juce::jlimit (0, 2, u)]); }
    juce::String uid (int u, const char* k) const { return juce::String (uPre (u)) + k; }
    float uval (int u, const char* k) const { const auto s = uid (u, k); return val (s.toRawUTF8()); }
    void  uset (int u, const char* k, float v) { const auto s = uid (u, k); begin (s.toRawUTF8()); setVal (s.toRawUTF8(), v); end (s.toRawUTF8()); }
    int   uMode (int u) const { return juce::jlimit (0, 2, juce::roundToInt (uval (u, "mode"))); }
    int   uTb   (int u) const { return juce::jlimit (0, 2, juce::roundToInt (uval (u, "tb"))); }
    bool  uOn   (int u) const { return uval (u, "on") > 0.5f; }
    double globalBpm (int u) const
    {
        return (uTb (u) == 1) ? (double) val ("bpm") : proc.hostBpm.load();
    }
    double unitMs (int u, int side) const
    {
        if (uTb (u) == 2) return (double) uval (u, side ? "msR" : "msL");
        const int div = juce::jlimit (0, 16, juce::roundToInt (uval (u, side ? "dR" : "dL")));
        return ac::divSeconds (div, globalBpm (u)) * 1000.0;
    }

    void rebindUnit()
    {
        const int u = activeTab;
        dimLnf.darkInk = (u == 2);
        auto bindK = [&] (std::unique_ptr<SA>& att, juce::Slider& sl, const char* suffix)
        {
            att.reset();
            const auto id = pid (T, inst, uid (u, suffix).toRawUTF8());
            att = std::make_unique<SA> (proc.apvts, id, sl);
            if (auto* q = proc.apvts.getParameter (id)) sl.setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        };
        bindK (fbA,      *fbK,      "fb");
        bindK (mixA,     *mixK,     "mx");
        bindK (modDepA,  *modDepK,  "md");
        bindK (modRateA, *modRateK, "mr");
        bindK (hpA,      *hpK,      "hp");
        bindK (lpA,      *lpK,      "lp");
        bindK (blurA,    *blurK,    "bl");
        bindK (panAmtA,  *panAmtK,  "pd");

        linkDragActive = false;
        lastHpNorm = hpK->valueToProportionOfLength (hpK->getValue());
        lastLpNorm = lpK->valueToProportionOfLength (lpK->getValue());
        if (uMode (u) != 2) editSide = 0;
        rebindPanRateKnob();
        repaint();
    }

    void rebindPanRateKnob()
    {
        const int u = activeTab;
        const bool pSync = uval (u, "ps") > 0.5f;
        panRateA.reset();
        const auto id = pid (T, inst, uid (u, pSync ? "pdiv" : "pr").toRawUTF8());
        panRateA = std::make_unique<SA> (proc.apvts, id, *panRateK);
        if (auto* q = proc.apvts.getParameter (id)) panRateK->setDoubleClickReturnValue (true, q->convertFrom0to1 (q->getDefaultValue()));
        boundPanSync = pSync;
    }

    void onFilterMoved (bool movedHp)
    {
        if (linking) return;
        const double curHpNorm = hpK->valueToProportionOfLength (hpK->getValue());
        const double curLpNorm = lpK->valueToProportionOfLength (lpK->getValue());
        const bool userDriven = linkDragActive
            || (movedHp ? hpK->isMouseOverOrDragging() : lpK->isMouseOverOrDragging());
        if (uval (activeTab, "flk") > 0.5f && userDriven)
        {
            linking = true;
            if (movedHp)
            {
                const double baseHp = linkDragActive ? linkAnchorHp : lastHpNorm;
                const double baseLp = linkDragActive ? linkAnchorLp : lastLpNorm;
                const double delta  = curHpNorm - baseHp;
                const double targetNorm = juce::jlimit (0.0, 1.0, baseLp - delta);
                const double minLp = std::min (20000.0, hpK->getValue() * 1.15);
                const double nextLp = juce::jlimit (minLp, 20000.0, lpK->proportionOfLengthToValue (targetNorm));
                lpK->setValue (nextLp, juce::sendNotificationSync);
            }
            else
            {
                const double baseHp = linkDragActive ? linkAnchorHp : lastHpNorm;
                const double baseLp = linkDragActive ? linkAnchorLp : lastLpNorm;
                const double delta  = curLpNorm - baseLp;
                const double targetNorm = juce::jlimit (0.0, 1.0, baseHp - delta);
                const double maxHp = std::max (20.0, lpK->getValue() / 1.15);
                const double nextHp = juce::jlimit (20.0, maxHp, hpK->proportionOfLengthToValue (targetNorm));
                hpK->setValue (nextHp, juce::sendNotificationSync);
            }
            linking = false;
        }
        lastHpNorm = hpK->valueToProportionOfLength (hpK->getValue());
        lastLpNorm = lpK->valueToProportionOfLength (lpK->getValue());
    }

    void closeInlineEdit()
    {
        if (msEdit) { removeChildComponent (msEdit.get()); msEdit.reset(); repaint (ledScreenRect().toNearestInt()); }
    }

    void openScreenPickerOrEdit (int side)
    {
        const int u = activeTab;
        const int tb = uTb (u);
        const bool rightSide = (uMode (u) == 2) && (side == 1);
        if (tb == 2)
        {
            // Edición directa de ms dentro de la pantalla LED
            closeInlineEdit();
            msEdit = std::make_unique<juce::TextEditor>();
            const auto sc = ledScreenRect();
            const auto r = (uMode (u) == 2)
                ? (rightSide ? sc.withLeft (sc.getCentreX()).reduced (6.f, 22.f) : sc.withWidth (sc.getWidth() * 0.5f).reduced (6.f, 22.f))
                : sc.reduced (14.f, 22.f);
            msEdit->setBounds (r.toNearestInt());
            msEdit->setJustification (juce::Justification::centred);
            msEdit->setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 20.f, juce::Font::bold)));
            msEdit->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff120404));
            msEdit->setColour (juce::TextEditor::textColourId, juce::Colour (0xffff453a));
            msEdit->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xffff453a).withAlpha (0.8f));
            msEdit->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xffffb82e));
            msEdit->setInputRestrictions (6, "0123456789.");
            msEdit->setText (juce::String (juce::roundToInt (uval (u, rightSide ? "msR" : "msL"))), false);
            msEdit->selectAll();
            auto commit = [this, u, rightSide]
            {
                if (! msEdit) return;
                const float v = juce::jlimit (1.f, 3500.f, msEdit->getText().getFloatValue());
                if (msEdit->getText().trim().isNotEmpty()) uset (u, rightSide ? "msR" : "msL", v);
                closeInlineEdit();
            };
            msEdit->onReturnKey = commit;
            msEdit->onFocusLost = commit;
            msEdit->onEscapeKey = [this] { closeInlineEdit(); };
            addAndMakeVisible (*msEdit);
            msEdit->grabKeyboardFocus();
            return;
        }
        // Menú rápido de las 17 divisiones musicales en HOST / BPM
        juce::PopupMenu menu;
        const int cur = juce::jlimit (0, 16, juce::roundToInt (uval (u, rightSide ? "dR" : "dL")));
        const auto& D = ac::divs();
        for (int k = 0; k < (int) D.size(); ++k)
            menu.addItem (k + 1, D[(size_t) k].name, true, k == cur);
        const auto target = localAreaToGlobal (ledScreenRect().toNearestInt());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (target),
            [this, u, rightSide] (int res)
            {
                if (res > 0) { uset (u, rightSide ? "dR" : "dL", (float) (res - 1)); repaint(); }
            });
    }

    void tapNow()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! taps.empty() && now - taps.back() > 2600.0) taps.clear();
        taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin());
        tapFlash = 1.f; tapDown = true;
        if (taps.size() < 2) { repaint (tapBtnRect().expanded (8.f).toNearestInt()); repaint (ledScreenRect().toNearestInt()); return; }

        // Intervalo exacto entre los dos últimos clics (1 a 1 con Waves H-Delay)
        const double dtSec = (taps.back() - taps[taps.size() - 2]) * 0.001;
        const int u = activeTab;
        const int tb = uTb (u);
        const bool rightSide = (uMode (u) == 2) && (editSide == 1);

        if (tb == 0)
        {
            // HOST: mantiene el tempo del DAW y cuantiza a la división musical más cercana (1/64T..2 Bar)
            const double curBpm = globalBpm (u);
            int bestDiv = 0; double bestErr = 1e9;
            const auto& D = ac::divs();
            for (int k = 0; k < (int) D.size(); ++k)
            {
                const double sec = ac::divSeconds (k, curBpm);
                const double err = std::abs (std::log (std::max (1e-4, sec) / std::max (1e-4, dtSec)));
                if (err < bestErr) { bestErr = err; bestDiv = k; }
            }
            uset (u, rightSide ? "dR" : "dL", (float) bestDiv);
        }
        else if (tb == 1)
        {
            // BPM: ajusta el BPM manual con promedio de los últimos golpes (redondeado a 0,5 BPM)
            double sum = 0; for (size_t k = 1; k < taps.size(); ++k) sum += taps[k] - taps[k - 1];
            const double bpmv = ac::tapToBpm (sum / (double) (taps.size() - 1) * 0.001);
            begin ("bpm"); setVal ("bpm", (float) bpmv); end ("bpm");
        }
        else
        {
            // MS: fija los milisegundos exactos del golpe (1..3500 ms)
            const float ms = juce::jlimit (1.f, 3500.f, (float) std::round (dtSec * 1000.0));
            uset (u, rightSide ? "msR" : "msL", ms);
        }
        repaint();
    }

    void stepDelay (int delta, bool fine)
    {
        const int u = activeTab;
        const bool rightSide = (uMode (u) == 2) && (editSide == 1);
        if (uTb (u) == 2)
        {
            const char* k = rightSide ? "msR" : "msL";
            const float step = fine ? 1.f : 10.f;
            uset (u, k, juce::jlimit (1.f, 3500.f, std::round (uval (u, k)) + (float) delta * step));
        }
        else
        {
            const char* k = rightSide ? "dR" : "dL";
            const int cur = juce::roundToInt (uval (u, k));
            const int n = (int) ac::divs().size();
            uset (u, k, (float) ((cur + delta + n) % n));
        }
        repaint();
    }

    // ---------------- Geometría del chasis 19" DIMENSION X
    juce::Rectangle<float> rackBox() const
    {
        const auto b = getLocalBounds().toFloat().reduced (16.f, 16.f);
        const float targetRatio = 1280.f / 700.f;
        float w = juce::jmin (b.getWidth(), 1340.f);
        float h = w / targetRatio;
        if (h > b.getHeight()) { h = b.getHeight(); w = h * targetRatio; }
        return b.withSizeKeepingCentre (w, h);
    }
    float earW() const { return rackBox().getWidth() * 0.044f; }
    juce::Rectangle<float> innerBox() const { return rackBox().reduced (earW(), 0.f); }
    juce::Rectangle<float> hdrRect()  const { const auto r = innerBox(); return r.withHeight (r.getHeight() * 0.100f); }
    juce::Rectangle<float> tabsRect() const { const auto r = innerBox(); return juce::Rectangle<float> (r.getX() + 14.f, hdrRect().getBottom() + 9.f, r.getWidth() - 28.f, r.getHeight() * 0.118f); }
    juce::Rectangle<float> tabRect (int u) const
    {
        const auto tr = tabsRect(); const float gap = 8.f, w = (tr.getWidth() - gap * 2.f) / 3.f;
        return { tr.getX() + (float) u * (w + gap), tr.getY(), w, tr.getHeight() };
    }
    juce::Rectangle<float> tabLedRect (int u) const
    {
        const auto t = tabRect (u); const float s = juce::jmin (18.f, t.getHeight() * 0.34f);
        return { t.getX() + 14.f, t.getCentreY() - s * 0.5f, s, s };
    }
    juce::Rectangle<float> upperPlate() const
    {
        const auto r = innerBox(); const float y = tabsRect().getBottom() + 12.f;
        return { r.getX() + 14.f, y, r.getWidth() - 28.f, r.getHeight() * 0.370f };
    }
    juce::Rectangle<float> lowerPlate() const
    {
        const auto r = innerBox(); const float y = upperPlate().getBottom() + 12.f;
        return { r.getX() + 14.f, y, r.getWidth() - 28.f, r.getHeight() * 0.272f };
    }
    juce::Rectangle<float> botBar() const
    {
        const auto r = innerBox(); const float y = lowerPlate().getBottom() + 10.f;
        return { r.getX() + 14.f, y, r.getWidth() - 28.f, r.getBottom() - y - 10.f };
    }

    // Sub-rectángulos del panel superior
    juce::Rectangle<float> tapBtnRect() const { const auto u = upperPlate(); return { u.getX() + u.getWidth() * 0.025f, u.getY() + u.getHeight() * 0.36f, u.getWidth() * 0.068f, u.getHeight() * 0.27f }; }
    juce::Rectangle<float> tbBtnRect (int k) const
    {
        const auto u = upperPlate(); const float x = u.getX() + u.getWidth() * 0.118f, w = u.getWidth() * 0.048f;
        const float y0 = u.getY() + u.getHeight() * 0.26f, h = u.getHeight() * 0.145f, g = u.getHeight() * 0.045f;
        return { x, y0 + (float) k * (h + g), w, h };
    }
    juce::Rectangle<float> ledScreenRect() const
    {
        const auto u = upperPlate();
        return { u.getX() + u.getWidth() * 0.175f, u.getY() + u.getHeight() * 0.26f, u.getWidth() * 0.148f, u.getHeight() * 0.525f };
    }
    juce::Rectangle<float> stepBtnRect (int k) const   // 0 up, 1 down
    {
        const auto sc = ledScreenRect(); const float w = upperPlate().getWidth() * 0.032f, h = sc.getHeight() * 0.45f;
        return { sc.getRight() + 8.f, k == 0 ? sc.getY() : sc.getBottom() - h, w, h };
    }
    juce::Rectangle<float> modeBtnRect (int idx) const  // 0 STEREO, 1 DUAL, 2 ØL, 3 PING PONG, 4 LoFi, 5 ØR
    {
        const auto u = upperPlate();
        const float x0 = u.getX() + u.getWidth() * 0.395f, y0 = u.getY() + u.getHeight() * 0.24f;
        const float w = u.getWidth() * 0.056f, h = u.getHeight() * 0.21f, gx = 6.f, gy = 7.f;
        const int colI = idx % 3, rowI = idx / 3;
        return { x0 + (float) colI * (w + gx), y0 + (float) rowI * (h + gy), w, h };
    }
    juce::Rectangle<float> analogSegRect (int k) const  // 0=OFF, 1..4
    {
        const auto m3 = modeBtnRect (3), m5 = modeBtnRect (5);
        const float x0 = m3.getX() + 56.f, x1 = m5.getRight();
        const float y = m3.getBottom() + 12.f, h = upperPlate().getHeight() * 0.135f;
        const float sw = (x1 - x0) / 5.f;
        return { x0 + (float) k * sw, y, sw, h };
    }
    juce::Rectangle<float> meterRect() const
    {
        const auto u = upperPlate();
        return { u.getRight() - u.getWidth() * 0.058f, u.getY() + u.getHeight() * 0.22f, u.getWidth() * 0.036f, u.getHeight() * 0.62f };
    }
    juce::Rectangle<float> clipLedRect() const
    {
        const auto m = meterRect();
        return { m.getCentreX() - 7.f, upperPlate().getY() + upperPlate().getHeight() * 0.12f, 14.f, 9.f };
    }

    // Sub-rectángulos del panel inferior (4 secciones: MOD 24% · FILTERS 26% · BLUR 22% · AUTO PAN 28%)
    juce::Rectangle<float> fxSecRect (int k) const
    {
        const auto lo = lowerPlate();
        static constexpr float xFrac[5] = { 0.00f, 0.24f, 0.51f, 0.72f, 1.00f };
        return { lo.getX() + lo.getWidth() * xFrac[k], lo.getY(), lo.getWidth() * (xFrac[k + 1] - xFrac[k]), lo.getHeight() };
    }
    juce::Rectangle<float> fxLedRect (int k) const
    {
        const auto s = fxSecRect (k);
        return { s.getX() + 16.f, s.getY() + 13.f, 15.f, 15.f };
    }
    juce::Rectangle<float> linkBtnRect() const
    {
        const auto s = fxSecRect (1);
        return { s.getCentreX() - 25.f, s.getCentreY() - 2.f, 50.f, 24.f };
    }
    juce::Rectangle<float> panSyncBtnRect() const
    {
        const auto s = fxSecRect (3);
        return { s.getRight() - 74.f, s.getCentreY() - 2.f, 56.f, 24.f };
    }

    // Sub-rectángulos de la barra inferior
    juce::Rectangle<float> duckLedRect() const
    {
        const auto b = botBar();
        return { b.getX() + 148.f, b.getCentreY() - 7.5f, 15.f, 15.f };
    }
    juce::Rectangle<float> routeSegRect (int k) const   // 0 PARALLEL, 1 SERIAL
    {
        const auto b = botBar();
        const float w = 68.f, h = juce::jmin (28.f, b.getHeight() * 0.68f);
        const float x0 = b.getRight() - 252.f;
        return { x0 + (float) k * w, b.getCentreY() - h * 0.5f, w, h };
    }

    void layoutCustom() override
    {
        const auto rb = rackBox();
        const auto hd = hdrRect();
        // Coloca el botón X de AdvWin justo al borde derecho del encabezado
        if (auto* cl = findChildWithID ("close")) cl->setBounds ((int) hd.getRight() - 32, (int) hd.getCentreY() - 13, 26, 26);

        // 3 Perillas principales más grandes en el panel superior (FEEDBACK · DRY/WET · OUT)
        const auto u = upperPlate();
        const float kx0 = u.getX() + u.getWidth() * 0.600f;
        const float kx1 = meterRect().getX() - 14.f;
        const float cell = (kx1 - kx0) / 3.f;
        const int big = juce::jlimit (62, 94, (int) juce::jmin (cell * 0.86f, u.getHeight() * 0.47f));
        const int ky = (int) (u.getY() + u.getHeight() * 0.28f);
        juce::Slider* topK[3] = { fbK.get(), mixK.get(), outK.get() };
        for (int k = 0; k < 3; ++k)
            topK[k]->setBounds ((int) (kx0 + cell * ((float) k + 0.5f)) - big / 2, ky, big, big);

        // Perillas FX en el panel inferior
        const auto lo = lowerPlate();
        const int sm = juce::jlimit (48, 72, (int) (lo.getHeight() * 0.44f));
        const int ly = (int) (lo.getY() + lo.getHeight() * 0.24f);
        {   // MODULATION
            const auto s = fxSecRect (0);
            modDepK->setBounds  ((int) (s.getX() + s.getWidth() * 0.32f) - sm / 2, ly, sm, sm);
            modRateK->setBounds ((int) (s.getX() + s.getWidth() * 0.72f) - sm / 2, ly, sm, sm);
        }
        {   // FILTERS
            const auto s = fxSecRect (1);
            hpK->setBounds ((int) (s.getX() + s.getWidth() * 0.22f) - sm / 2, ly, sm, sm);
            lpK->setBounds ((int) (s.getX() + s.getWidth() * 0.78f) - sm / 2, ly, sm, sm);
        }
        {   // BLUR
            const auto s = fxSecRect (2);
            blurK->setBounds ((int) s.getCentreX() - sm / 2, ly, sm, sm);
        }
        {   // AUTO PAN
            const auto s = fxSecRect (3);
            panAmtK->setBounds  ((int) (s.getX() + s.getWidth() * 0.24f) - sm / 2, ly, sm, sm);
            panRateK->setBounds ((int) (s.getX() + s.getWidth() * 0.56f) - sm / 2, ly, sm, sm);
        }

        // Fader DUCKING (TOTAL)
        const auto b = botBar();
        const float fx0 = duckLedRect().getRight() + 16.f;
        const float fx1 = juce::jmin (routeSegRect (0).getX() - 78.f, fx0 + 270.f);
        dkS.setBounds ((int) fx0, (int) b.getY() + 4, (int) juce::jmax (100.f, fx1 - fx0), (int) b.getHeight() - 8);
        (void) rb;
    }

    // ---------------- Helpers de pintado hardware (cero plástico)
    static void drawRackScrew (juce::Graphics& g, juce::Point<float> c, float r)
    {
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillEllipse (c.x - r - 1.f, c.y - r - 1.f, (r + 1.f) * 2.f, (r + 1.f) * 2.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9fa4ad), c.x - r, c.y - r,
                                                 juce::Colour (0xff2b2e33), c.x + r, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.f, r * 2.f);
        g.setColour (juce::Colour (0xff121316));
        g.drawLine (c.x - r * 0.55f, c.y, c.x + r * 0.55f, c.y, 1.3f);
        g.drawLine (c.x, c.y - r * 0.55f, c.x, c.y + r * 0.55f, 1.3f);
    }

    static void drawSquareLed (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, bool lit)
    {
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillRoundedRectangle (r.expanded (1.5f), 3.f);
        if (lit)
        {
            g.setColour (c.withAlpha (0.28f));
            g.fillRoundedRectangle (r.expanded (3.5f), 4.5f);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.55f), r.getX(), r.getY(), c.darker (0.2f), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 2.2f);
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.fillRoundedRectangle (r.reduced (2.5f).withHeight (r.getHeight() * 0.32f), 1.f);
        }
        else
        {
            g.setColour (c.darker (2.6f).withAlpha (0.65f));
            g.fillRoundedRectangle (r, 2.2f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawRoundedRectangle (r, 2.2f, 1.f);
    }

    static void drawMattePlate (juce::Graphics& g, juce::Rectangle<float> r, int unitIdx)
    {
        // 0 = azul cobalto · 1 = morado anodizado · 2 = amarillo/oro anodizado vintage
        static constexpr juce::uint32 topHex[3] = { 0xff1e519d, 0xff4f3088, 0xffd5ae44 };
        static constexpr juce::uint32 botHex[3] = { 0xff133873, 0xff331c5e, 0xffae8828 };
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.f, 2.f), 10.f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (topHex[unitIdx]), r.getCentreX(), r.getY(),
                                                 juce::Colour (botHex[unitIdx]), r.getCentreX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.f);
        // Grano fino metálico anodizado horizontal (acabado mate industrial)
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (r, 10.f); g.reduceClipRegion (clip);
            juce::Random rnd (31 + unitIdx * 7);
            for (float y = r.getY(); y < r.getBottom(); y += 2.f)
            {
                g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.015f + 0.018f * rnd.nextFloat()));
                g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            }
        }
        g.setColour (juce::Colours::white.withAlpha (unitIdx == 2 ? 0.28f : 0.16f));
        g.drawLine (r.getX() + 12.f, r.getY() + 1.f, r.getRight() - 12.f, r.getY() + 1.f, 1.f);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawRoundedRectangle (r, 10.f, 1.4f);
    }

    static void drawHwButton (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& txt,
                              bool lit, bool hasLed, juce::Colour litCol = juce::Colour (0xfff59e0b), float fontSize = 11.f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (r.translated (0.f, 1.5f), 4.f);
        if (lit && ! hasLed)
        {
            g.setGradientFill (juce::ColourGradient (litCol.withAlpha (0.34f).overlaidWith (juce::Colour (0xff261d0c)), r.getX(), r.getY(),
                                                     litCol.withAlpha (0.16f).overlaidWith (juce::Colour (0xff15120c)), r.getX(), r.getBottom(), false));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff272a30), r.getX(), r.getY(),
                                                     juce::Colour (0xff15171b), r.getX(), r.getBottom(), false));
        }
        g.fillRoundedRectangle (r, 4.f);
        g.setColour (lit ? litCol.withAlpha (0.85f) : juce::Colours::black.withAlpha (0.85f));
        g.drawRoundedRectangle (r, 4.f, lit ? 1.3f : 1.1f);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawLine (r.getX() + 3.f, r.getY() + 1.f, r.getRight() - 3.f, r.getY() + 1.f, 1.f);

        if (hasLed)
        {
            const float ls = 8.5f;
            drawSquareLed (g, { r.getCentreX() - ls * 0.5f, r.getY() + 5.f, ls, ls }, litCol, lit);
            g.setColour (lit ? juce::Colours::white : juce::Colour (0xffc9cdd4));
            g.setFont (font (fontSize, true));
            g.drawFittedText (txt, r.withTrimmedTop (14.f).reduced (2.f, 1.f).toNearestInt(), juce::Justification::centred, 2, 0.85f);
        }
        else
        {
            g.setColour (lit ? litCol.brighter (0.45f) : juce::Colour (0xffd5d8de));
            g.setFont (font (fontSize, true));
            g.drawFittedText (txt, r.reduced (2.f, 1.f).toNearestInt(), juce::Justification::centred, 1, 0.85f);
        }
    }

    // Logo industrial "DIMENSION X" (X roja con rayas horizontales)
    static void drawLogo (juce::Graphics& g, juce::Rectangle<float> hd)
    {
        const float fh = juce::jlimit (18.f, 27.f, hd.getHeight() * 0.56f);
        const auto f = font (fh, true).italicised();
        g.setFont (f);
        const float x0 = hd.getX() + 16.f;
        const float dimW = f.getStringWidthFloat ("DIMENSION");
        g.setColour (juce::Colour (0xfff0f2f5));
        g.drawText ("DIMENSION", juce::Rectangle<float> (x0, hd.getY(), dimW + 10.f, hd.getHeight()), juce::Justification::centredLeft);

        // X roja estilizada con rayas horizontales
        const float xx = x0 + dimW + 5.f, xw = fh * 0.92f, xh = fh * 0.88f, xy = hd.getCentreY() - xh * 0.5f;
        juce::Path xp;
        const float sl = xw * 0.22f, th = xw * 0.28f;
        // diagonal 1 (\)
        xp.startNewSubPath (xx + sl * 0.4f, xy);
        xp.lineTo (xx + sl * 0.4f + th, xy);
        xp.lineTo (xx + xw, xy + xh);
        xp.lineTo (xx + xw - th, xy + xh);
        xp.closeSubPath();
        // diagonal 2 (/)
        xp.startNewSubPath (xx + xw + sl * 0.3f, xy);
        xp.lineTo (xx + xw + sl * 0.3f - th, xy);
        xp.lineTo (xx - sl * 0.2f, xy + xh);
        xp.lineTo (xx - sl * 0.2f + th, xy + xh);
        xp.closeSubPath();

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8342a), xx, xy, juce::Colour (0xffa81812), xx, xy + xh, false));
        g.fillPath (xp);
        // Rayas horizontales oscuras sobre la X (estética hardware 80s)
        g.setColour (juce::Colour (0xff15171a));
        for (int k = 1; k < 6; ++k)
            g.fillRect (xx - 6.f, xy + xh * (float) k / 6.f - 0.6f, xw + 16.f, 1.3f);

        // Subtítulo espaciado en cursiva
        const float subX = xx + xw + 18.f;
        spacedText (g, "TRIPLE DELAY ENGINE", juce::Rectangle<float> (subX, hd.getY(), 260.f, hd.getHeight()),
                    juce::jlimit (10.f, 13.f, hd.getHeight() * 0.26f), 2.4f, juce::Colour (0xffcfd4dc), false);

        // 3 barritas inclinadas azul · morado · amarillo arriba a la derecha
        static constexpr juce::uint32 bars[3] = { 0xff2aa8f5, 0xff9b5cf6, 0xfff5b528 };
        const float bw = 28.f, bh = 7.f, gap = 7.f;
        const float bx0 = hd.getRight() - 156.f, by = hd.getCentreY() - bh * 0.5f;
        for (int k = 0; k < 3; ++k)
        {
            const float bx = bx0 + (float) k * (bw + gap);
            juce::Path bp;
            bp.startNewSubPath (bx + 5.f, by); bp.lineTo (bx + bw + 5.f, by);
            bp.lineTo (bx + bw, by + bh); bp.lineTo (bx, by + bh); bp.closeSubPath();
            g.setColour (juce::Colour (bars[k]));
            g.fillPath (bp);
        }
    }

    void ensureBgCache (int u)
    {
        const auto rb = rackBox().toNearestInt();
        if (rb.getWidth() < 40 || rb.getHeight() < 40) return;
        if (cacheBounds == rb && bgCache[u].isValid()) return;
        if (cacheBounds != rb) { for (auto& im : bgCache) im = {}; cacheBounds = rb; }

        juce::Image im (juce::Image::ARGB, rb.getWidth(), rb.getHeight(), true);
        juce::Graphics g (im);
        g.addTransform (juce::AffineTransform::translation ((float) -rb.getX(), (float) -rb.getY()));

        const auto rbf = rackBox();
        const auto in  = innerBox();
        const bool darkInk = (u == 2);
        const juce::Colour divCol = darkInk ? juce::Colour (0xff171510).withAlpha (0.38f) : juce::Colours::white.withAlpha (0.30f);

        // Chasis 19" de acero negro mate envejecido + orejas de rack
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1f23), rbf.getX(), rbf.getY(),
                                                 juce::Colour (0xff111215), rbf.getX(), rbf.getBottom(), false));
        g.fillRoundedRectangle (rbf, 6.f);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (rbf.toNearestInt());
            juce::Random rnd (9);
            for (float y = rbf.getY(); y < rbf.getBottom(); y += 2.f)
            {
                g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.014f * rnd.nextFloat()));
                g.drawHorizontalLine ((int) y, rbf.getX(), rbf.getRight());
            }
        }
        const float ew = earW();
        for (int side = 0; side < 2; ++side)
        {
            const juce::Rectangle<float> ear (side ? rbf.getRight() - ew : rbf.getX(), rbf.getY(), ew, rbf.getHeight());
            g.setColour (juce::Colours::black.withAlpha (0.32f)); g.fillRect (ear);
            g.setColour (juce::Colour (0xff070809));
            g.drawVerticalLine ((int) (side ? ear.getX() : ear.getRight()), rbf.getY() + 2.f, rbf.getBottom() - 2.f);
            g.setColour (juce::Colour (0xff6e5a44).withAlpha (0.28f));
            g.drawVerticalLine ((int) (side ? ear.getX() + 1.f : ear.getRight() - 1.f), rbf.getY() + 6.f, rbf.getBottom() - 6.f);
            for (float fy : { 0.14f, 0.86f })
            {
                const juce::Rectangle<float> slot (ear.getCentreX() - 9.f, rbf.getY() + rbf.getHeight() * fy - 5.f, 18.f, 10.f);
                g.setColour (juce::Colour (0xff050506)); g.fillRoundedRectangle (slot, 5.f);
                g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawRoundedRectangle (slot, 5.f, 0.9f);
            }
        }
        g.setColour (juce::Colour (0xff584938).withAlpha (0.45f)); g.drawRoundedRectangle (rbf.reduced (1.f), 6.f, 1.2f);
        g.setColour (juce::Colours::black);                        g.drawRoundedRectangle (rbf, 6.f, 1.5f);

        for (float sy : { hdrRect().getCentreY(), lowerPlate().getY() + 14.f, botBar().getCentreY() })
        {
            drawRackScrew (g, { in.getX() + 7.f, sy }, 4.6f);
            drawRackScrew (g, { in.getRight() - 7.f, sy }, 4.6f);
        }

        const auto hd = hdrRect();
        drawLogo (g, hd);
        g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawHorizontalLine ((int) hd.getBottom(), in.getX() + 2.f, in.getRight() - 2.f);
        g.setColour (juce::Colours::white.withAlpha (0.09f)); g.drawHorizontalLine ((int) hd.getBottom() + 1, in.getX() + 2.f, in.getRight() - 2.f);

        // Paneles anodizados estáticos (superior e inferior) + divisores serigrafiados
        const auto up = upperPlate(), lo = lowerPlate();
        drawMattePlate (g, up, u);
        for (float fx : { 0.105f, 0.382f, 0.584f })
        {
            g.setColour (divCol);
            g.drawVerticalLine ((int) (up.getX() + up.getWidth() * fx), up.getY() + 14.f, up.getBottom() - 14.f);
        }
        drawMattePlate (g, lo, u);
        for (int k = 1; k < 4; ++k)
        {
            g.setColour (divCol);
            g.drawVerticalLine ((int) fxSecRect (k).getX(), lo.getY() + 12.f, lo.getBottom() - 12.f);
        }

        const auto bb = botBar();
        g.setColour (juce::Colour (0xff0c0d10)); g.fillRoundedRectangle (bb, 6.f);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (bb, 6.f, 1.f);

        bgCache[u] = im;
    }

    void paintCustom (juce::Graphics& g) override
    {
        const auto rb = rackBox();
        const int u = activeTab;
        const bool darkInk = (u == 2);
        const juce::Colour ink    = darkInk ? juce::Colour (0xff171510) : juce::Colour (0xfff4f6fa);
        const juce::Colour inkDim = darkInk ? juce::Colour (0xff2c271d) : juce::Colour (0xffd2def0);

        // Velo oscuro + blit instantáneo del chasis y placas cacheadas (60 FPS sin lag)
        g.fillAll (juce::Colours::black.withAlpha (0.76f));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (rb.expanded (4.f).translated (0.f, 6.f), 8.f);
        ensureBgCache (u);
        if (bgCache[u].isValid()) g.drawImageAt (bgCache[u], cacheBounds.getX(), cacheBounds.getY());

        // 3) Tres pestañas idénticas (SLAPBACK azul · STEREO morado · LONG oro)
        static const char* modeShort[3] = { "STEREO", "PING PONG", "DUAL L/R" };
        for (int k = 0; k < 3; ++k)
        {
            const auto tr = tabRect (k);
            const bool sel = (k == u);
            const bool onK = uOn (k);
            if (sel)
            {
                static constexpr juce::uint32 tTop[3] = { 0xff225bb2, 0xff5a3899, 0xffdfb84e };
                static constexpr juce::uint32 tBot[3] = { 0xff143975, 0xff361e64, 0xffb18b2a };
                g.setGradientFill (juce::ColourGradient (juce::Colour (tTop[k]), tr.getX(), tr.getY(),
                                                         juce::Colour (tBot[k]), tr.getX(), tr.getBottom(), false));
                g.fillRoundedRectangle (tr, 6.f);
                g.setColour (k == 2 ? juce::Colour (0xffffe28a) : uLed (k).brighter (0.3f));
                g.drawRoundedRectangle (tr, 6.f, 1.5f);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff23262c), tr.getX(), tr.getY(),
                                                         juce::Colour (0xff15171b), tr.getX(), tr.getBottom(), false));
                g.fillRoundedRectangle (tr, 6.f);
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.drawRoundedRectangle (tr, 6.f, 1.f);
            }
            drawSquareLed (g, tabLedRect (k), uLed (k), onK);
            const juce::Colour tInk = (sel && k == 2) ? juce::Colour (0xff181510) : (sel ? juce::Colours::white : juce::Colour (0xffd0d5df));
            const juce::Colour sInk = (sel && k == 2) ? juce::Colour (0xff2d2618) : (sel ? juce::Colour (0xffd5e4fa) : juce::Colour (0xff8a909d));
            const float tx = tabLedRect (k).getRight() + 12.f;
            g.setColour (tInk.withAlpha (onK ? 1.f : 0.45f));
            g.setFont (font (juce::jlimit (14.f, 18.f, tr.getHeight() * 0.30f), true));
            g.drawText (uName (k), juce::Rectangle<float> (tx, tr.getY() + tr.getHeight() * 0.14f, tr.getWidth() * 0.55f, tr.getHeight() * 0.42f), juce::Justification::centredLeft);

            // Subtítulo vivo: MODO · tiempo (división o ms)
            juce::String tmStr;
            if (uTb (k) == 2) tmStr = juce::String (juce::roundToInt (uval (k, "msL"))) + " ms";
            else              tmStr = ac::divs()[(size_t) juce::jlimit (0, 16, juce::roundToInt (uval (k, "dL")))].name;
            g.setColour (sInk.withAlpha (onK ? 0.9f : 0.45f));
            g.setFont (font (juce::jlimit (10.f, 12.f, tr.getHeight() * 0.20f), true));
            g.drawText (juce::String (modeShort[uMode (k)]) + juce::String::fromUTF8 (" · ") + tmStr,
                        juce::Rectangle<float> (tx, tr.getY() + tr.getHeight() * 0.54f, tr.getWidth() * 0.58f, tr.getHeight() * 0.32f), juce::Justification::centredLeft);

            // MIX % a la derecha de la pestaña
            const int mx = juce::roundToInt (uval (k, "mx"));
            g.setColour (tInk.withAlpha (onK ? 0.95f : 0.45f));
            g.setFont (font (juce::jlimit (14.f, 18.f, tr.getHeight() * 0.30f), true));
            g.drawText (juce::String (mx) + "%", juce::Rectangle<float> (tr.getRight() - 74.f, tr.getY() + tr.getHeight() * 0.14f, 60.f, tr.getHeight() * 0.42f), juce::Justification::centredRight);
            g.setColour (sInk);
            g.setFont (font (9.5f, true));
            g.drawText ("MIX", juce::Rectangle<float> (tr.getRight() - 74.f, tr.getY() + tr.getHeight() * 0.54f, 60.f, tr.getHeight() * 0.28f), juce::Justification::centredRight);
        }

        // 4) CONTROLES DEL PANEL SUPERIOR (la placa metálica ya está en bgCache)
        const auto up = upperPlate();

        // Sección TAP con respuesta visual inmediata en cada golpe (destello ámbar + hundimiento)
        const auto tapR = tapBtnRect();
        g.setColour (ink); g.setFont (font (12.f, true));
        g.drawText ("TAP", juce::Rectangle<float> (tapR.getX() - 10.f, up.getY() + 14.f, tapR.getWidth() + 20.f, 18.f), juce::Justification::centred);
        {
            const auto drawR = tapDown ? tapR.translated (0.f, 2.f) : tapR;
            if (tapFlash > 0.02f)
            {
                g.setColour (juce::Colour (0xffffb830).withAlpha (0.48f * tapFlash));
                g.fillRoundedRectangle (drawR.expanded (4.5f), 7.f);
            }
            drawHwButton (g, drawR, "TAP", tapDown || tapFlash > 0.12f, true, juce::Colour (0xffffb82e), 14.5f);
            if (tapFlash > 0.15f)
            {
                g.setColour (juce::Colour (0xffffe08a).withAlpha (0.35f * tapFlash));
                g.fillRoundedRectangle (drawR.reduced (1.5f), 3.f);
            }
        }
        const int curTb = uTb (u);
        g.setColour (inkDim); g.setFont (font (10.f, true));
        g.drawText (curTb == 0 ? "TO NOTE" : (curTb == 1 ? "TO BPM" : "TO MS"),
                    juce::Rectangle<float> (tapR.getX() - 10.f, tapR.getBottom() + 8.f, tapR.getWidth() + 20.f, 16.f), juce::Justification::centred);

        // Sección DELAY TIME
        const auto sc = ledScreenRect();
        g.setColour (ink); g.setFont (font (12.f, true));
        g.drawText ("DELAY TIME", juce::Rectangle<float> (sc.getX() - 30.f, up.getY() + 12.f, sc.getWidth() + 60.f, 18.f), juce::Justification::centred);
        static const char* tbN[3] = { "HOST", "BPM", "MS" };
        for (int k = 0; k < 3; ++k) drawHwButton (g, tbBtnRect (k), tbN[k], curTb == k, false, juce::Colour (0xfff59e0b), 10.5f);

        // Pantalla LED roja vintage
        g.setColour (juce::Colour (0xff050607)); g.fillRoundedRectangle (sc, 5.f);
        g.setColour (juce::Colour (0xff260909)); g.drawRoundedRectangle (sc.reduced (1.5f), 4.f, 1.f);
        g.setColour (juce::Colours::black);      g.drawRoundedRectangle (sc, 5.f, 1.8f);
        {
            const int md = uMode (u);
            const auto redMain = juce::Colour (0xffff382c);
            const auto redSoft = juce::Colour (0xffc92a22);
            // Etiquetas L / R en esquinas superiores (en DUAL L/R resaltan el lado que se edita)
            g.setFont (font (10.5f, true));
            g.setColour (md == 2 ? (editSide == 0 ? redMain : redSoft.withAlpha (0.45f)) : redSoft.withAlpha (0.75f));
            g.drawText ("L", sc.reduced (7.f, 5.f), juce::Justification::topLeft);
            g.setColour (md == 2 ? (editSide == 1 ? redMain : redSoft.withAlpha (0.45f)) : redSoft.withAlpha (0.75f));
            g.drawText ("R", sc.reduced (7.f, 5.f), juce::Justification::topRight);

            auto fmtTime = [&] (int side) -> juce::String
            {
                if (curTb == 2) return juce::String (juce::roundToInt (uval (u, side ? "msR" : "msL"))) + " ms";
                return ac::divs()[(size_t) juce::jlimit (0, 16, juce::roundToInt (uval (u, side ? "dR" : "dL")))].name;
            };
            const double msL = unitMs (u, 0), msR = unitMs (u, 1);

            if (md == 2)
            {
                // DUAL L/R: dos tiempos visibles lado a lado, clic en L o R elige cuál edita DELAY
                const auto lBox = sc.withWidth (sc.getWidth() * 0.5f).reduced (4.f, 18.f);
                const auto rBox = sc.withLeft (sc.getCentreX()).reduced (4.f, 18.f);
                g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jlimit (16.f, 22.f, sc.getHeight() * 0.24f), juce::Font::bold)));
                g.setColour (editSide == 0 ? redMain : redSoft.withAlpha (0.65f));
                g.drawFittedText (fmtTime (0), lBox.toNearestInt(), juce::Justification::centred, 1, 0.75f);
                g.setColour (editSide == 1 ? redMain : redSoft.withAlpha (0.65f));
                g.drawFittedText (fmtTime (1), rBox.toNearestInt(), juce::Justification::centred, 1, 0.75f);
                // Línea guía bajo el lado activo
                const auto actB = editSide == 0 ? lBox : rBox;
                g.setColour (redMain.withAlpha (0.75f));
                g.fillRect (actB.getX() + 8.f, actB.getBottom() - 2.f, actB.getWidth() - 16.f, 1.5f);
                g.setFont (font (10.f, true)); g.setColour (redSoft);
                g.drawText (msS (msL), sc.reduced (7.f, 5.f), juce::Justification::bottomLeft);
                g.drawText (msS (msR), sc.reduced (7.f, 5.f), juce::Justification::bottomRight);
            }
            else
            {
                // STEREO / PING PONG: lectura principal grande centrada
                const juce::String bigTxt = fmtTime (0);
                g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jlimit (22.f, 32.f, sc.getHeight() * 0.34f), juce::Font::bold)));
                g.setColour (redMain.withAlpha (0.20f));
                g.drawFittedText (bigTxt, sc.reduced (8.f, 16.f).translated (0.f, 1.f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
                g.setColour (redMain);
                g.drawFittedText (bigTxt, sc.reduced (8.f, 16.f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
                g.setFont (font (10.5f, true)); g.setColour (redSoft);
                g.drawText (msS (msL), sc.reduced (8.f, 5.f), juce::Justification::bottomLeft);
                g.drawText (curTb == 2 ? "FREE" : (juce::String (globalBpm (u), 0) + " BPM"), sc.reduced (8.f, 5.f), juce::Justification::bottomRight);
            }
            if (tapFlash > 0.08f)
            {
                g.setColour (juce::Colour (0xffffb82e).withAlpha (tapFlash));
                g.setFont (font (9.5f, true));
                g.drawText ("TAP", sc.reduced (6.f, 4.f), juce::Justification::centredTop);
            }
        }
        drawHwButton (g, stepBtnRect (0), juce::String::fromUTF8 ("▲"), false, false, juce::Colour (0xfff59e0b), 12.f);
        drawHwButton (g, stepBtnRect (1), juce::String::fromUTF8 ("▼"), false, false, juce::Colour (0xfff59e0b), 12.f);

        // Sección MODE (sin MONO: STEREO · DUAL L/R · Ø L · PING PONG · LoFi · Ø R + ANALOG OFF|1|2|3|4)
        const auto m0 = modeBtnRect (0), m2 = modeBtnRect (2);
        g.setColour (ink); g.setFont (font (12.f, true));
        g.drawText ("MODE", juce::Rectangle<float> (m0.getX(), up.getY() + 12.f, m2.getRight() - m0.getX(), 18.f), juce::Justification::centred);
        const int curMd = uMode (u);
        drawHwButton (g, modeBtnRect (0), "STEREO",    curMd == 0,            true, juce::Colour (0xfff59e0b), 9.5f);
        drawHwButton (g, modeBtnRect (1), "DUAL L/R",  curMd == 2,            true, juce::Colour (0xfff59e0b), 9.5f);
        drawHwButton (g, modeBtnRect (2), juce::String::fromUTF8 ("Ø L"), uval (u, "iL") > 0.5f, true, juce::Colour (0xfff59e0b), 10.f);
        drawHwButton (g, modeBtnRect (3), "PING PONG", curMd == 1,            true, juce::Colour (0xfff59e0b), 9.f);
        drawHwButton (g, modeBtnRect (4), "LoFi",      uval (u, "lo") > 0.5f, true, juce::Colour (0xfff59e0b), 10.f);
        drawHwButton (g, modeBtnRect (5), juce::String::fromUTF8 ("Ø R"), uval (u, "iR") > 0.5f, true, juce::Colour (0xfff59e0b), 10.f);

        // Selector ANALOG OFF | 1 | 2 | 3 | 4 (1 a 1 H-Delay)
        const auto a0 = analogSegRect (0), a4 = analogSegRect (4);
        g.setColour (ink); g.setFont (font (10.5f, true));
        g.drawText ("ANALOG", juce::Rectangle<float> (modeBtnRect (3).getX(), a0.getY(), 54.f, a0.getHeight()), juce::Justification::centredLeft);
        const juce::Rectangle<float> aStrip (a0.getX(), a0.getY(), a4.getRight() - a0.getX(), a0.getHeight());
        g.setColour (juce::Colour (0xff131518)); g.fillRoundedRectangle (aStrip, 4.f);
        g.setColour (juce::Colours::black);      g.drawRoundedRectangle (aStrip, 4.f, 1.1f);
        const int curAn = juce::jlimit (0, 4, juce::roundToInt (uval (u, "an")));
        static const char* anLbl[5] = { "OFF", "1", "2", "3", "4" };
        for (int k = 0; k < 5; ++k)
        {
            const auto seg = analogSegRect (k);
            if (k == curAn)
            {
                g.setColour (juce::Colour (0xfff59e0b).withAlpha (0.28f));
                g.fillRoundedRectangle (seg.reduced (1.5f), 3.f);
                g.setColour (juce::Colour (0xfff59e0b).withAlpha (0.9f));
                g.drawRoundedRectangle (seg.reduced (1.5f), 3.f, 1.f);
            }
            if (k > 0) { g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawVerticalLine ((int) seg.getX(), seg.getY() + 3.f, seg.getBottom() - 3.f); }
            g.setColour (k == curAn ? juce::Colour (0xffffd67a) : juce::Colour (0xff9aa0ab));
            g.setFont (font (10.f, true));
            g.drawText (anLbl[k], seg, juce::Justification::centred);
        }

        // Etiquetas y valores de las 3 perillas principales (FEEDBACK · DRY/WET · OUT)
        {
            juce::Slider* topK[3] = { fbK.get(), mixK.get(), outK.get() };
            const char* topN[3]   = { "FEEDBACK", "DRY / WET", "OUT" };
            juce::String topV[3]  = {
                juce::String (juce::roundToInt (fbK->getValue())) + " %",
                juce::String (juce::roundToInt (mixK->getValue())) + " %",
                (outK->getValue() > 0.05 ? "+" : "") + juce::String (outK->getValue(), 1) + " dB"
            };
            for (int k = 0; k < 3; ++k)
            {
                const auto kb = topK[k]->getBounds().toFloat();
                g.setColour (ink); g.setFont (font (12.f, true));
                g.drawText (topN[k], juce::Rectangle<float> (kb.getCentreX() - 52.f, kb.getY() - 22.f, 104.f, 16.f), juce::Justification::centred);
                g.setColour (inkDim); g.setFont (font (12.f, true));
                g.drawText (topV[k], juce::Rectangle<float> (kb.getCentreX() - 52.f, kb.getBottom() + 8.f, 104.f, 16.f), juce::Justification::centred);
            }
        }

        // Medidor estéreo L/R empotrado + LED de CLIP
        {
            const auto cr = clipLedRect();
            g.setColour (juce::Colour (0xff0a0b0d)); g.fillRoundedRectangle (cr.expanded (1.5f), 3.f);
            g.setColour (clipLatch ? juce::Colour (0xffff3830) : juce::Colour (0xff4a1313));
            g.fillRoundedRectangle (cr, 2.5f);
            const auto mr = meterRect();
            g.setColour (juce::Colour (0xff090a0c)); g.fillRoundedRectangle (mr, 4.f);
            g.setColour (juce::Colours::black);      g.drawRoundedRectangle (mr, 4.f, 1.4f);
            const int segs = 16;
            const float pad = 4.f, bw = (mr.getWidth() - pad * 3.f) * 0.5f, sh = (mr.getHeight() - pad * 2.f) / (float) segs;
            const float pks[2] = { meterL, meterR };
            for (int ch = 0; ch < 2; ++ch)
            {
                const float db = juce::Decibels::gainToDecibels (pks[ch], -60.f);
                const float norm = juce::jlimit (0.f, 1.f, (db + 48.f) / 48.f);
                const float cx = mr.getX() + pad + (float) ch * (bw + pad);
                for (int s = 0; s < segs; ++s)
                {
                    const float frac = (float) (s + 1) / (float) segs;
                    const bool lit = norm >= frac - 0.03f;
                    const juce::Colour sc = s >= 13 ? juce::Colour (0xffef4444) : (s >= 10 ? juce::Colour (0xfffacc15) : juce::Colour (0xff22c55e));
                    const float sy = mr.getBottom() - pad - (float) (s + 1) * sh;
                    g.setColour (lit ? sc : sc.darker (2.8f).withAlpha (0.45f));
                    g.fillRoundedRectangle (cx, sy + 1.f, bw, sh - 2.2f, 1.f);
                }
            }
            g.setColour (inkDim); g.setFont (font (10.f, true));
            g.drawText ("L   R", juce::Rectangle<float> (mr.getX() - 4.f, mr.getBottom() + 4.f, mr.getWidth() + 8.f, 14.f), juce::Justification::centred);
        }

        // 5) CONTROLES DEL PANEL INFERIOR (placa ya cacheada en bgCache)
        const char* fxTitles[4] = { "MODULATION", "FILTERS", "BLUR", "AUTO PAN" };
        const juce::Colour fxCols[4] = { juce::Colour (0xffa855f7), juce::Colour (0xff38bdf8), juce::Colour (0xffe5e7eb), juce::Colour (0xfff59e0b) };
        const char* fxOnId[4] = { "mdOn", "flOn", "blOn", "pnOn" };
        for (int k = 0; k < 4; ++k)
        {
            const auto sr = fxSecRect (k);
            const bool fOn = uval (u, fxOnId[k]) > 0.5f;
            const auto lr = fxLedRect (k);
            drawSquareLed (g, lr, fxCols[k], fOn);
            g.setColour (ink.withAlpha (fOn ? 1.f : 0.45f)); g.setFont (font (12.f, true));
            g.drawText (fxTitles[k], juce::Rectangle<float> (lr.getRight() + 9.f, lr.getY() - 2.f, sr.getWidth() - 40.f, 19.f), juce::Justification::centredLeft);
        }

        // Botones LINK (en FILTERS) y SYNC (en AUTO PAN)
        drawHwButton (g, linkBtnRect(),    "LINK", uval (u, "flk") > 0.5f, false, juce::Colour (0xfff59e0b), 10.5f);
        drawHwButton (g, panSyncBtnRect(), "SYNC", uval (u, "ps")  > 0.5f, false, juce::Colour (0xfff59e0b), 10.5f);

        // Etiquetas y valores de las 7 perillas FX inferiores
        auto drawFxLbl = [&] (juce::Slider* sl, const char* name, const juce::String& valStr)
        {
            const auto kb = sl->getBounds().toFloat();
            g.setColour (ink); g.setFont (font (10.5f, true));
            g.drawText (name, juce::Rectangle<float> (kb.getCentreX() - 44.f, kb.getBottom() + 4.f, 88.f, 14.f), juce::Justification::centred);
            g.setColour (inkDim); g.setFont (font (10.5f, true));
            g.drawText (valStr, juce::Rectangle<float> (kb.getCentreX() - 44.f, kb.getBottom() + 18.f, 88.f, 14.f), juce::Justification::centred);
        };
        const bool pSync = uval (u, "ps") > 0.5f;
        const juce::String panRateStr = pSync
            ? juce::String (ac::divs()[(size_t) juce::jlimit (0, 16, juce::roundToInt (panRateK->getValue()))].name)
            : (juce::String (panRateK->getValue(), 2) + " Hz");

        drawFxLbl (modDepK.get(),  "DEPTH",    modDepK->getValue() < 0.5 ? "OFF" : juce::String (juce::roundToInt (modDepK->getValue())) + " %");
        drawFxLbl (modRateK.get(), "RATE",     juce::String (modRateK->getValue(), 2) + " Hz");
        auto hzDim = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        drawFxLbl (hpK.get(),      "HI PASS",  hpK->getValue() <= 20.5 ? "OFF" : hzDim (hpK->getValue()));
        drawFxLbl (lpK.get(),      "LO PASS",  lpK->getValue() >= 19900 ? "OFF" : hzDim (lpK->getValue()));
        drawFxLbl (blurK.get(),    "DISTANCE", blurK->getValue() < 0.5 ? "OFF" : juce::String (juce::roundToInt (blurK->getValue())) + " %");
        drawFxLbl (panAmtK.get(),  "AMOUNT",   panAmtK->getValue() < 0.5 ? "OFF" : juce::String (juce::roundToInt (panAmtK->getValue())) + " %");
        drawFxLbl (panRateK.get(), "RATE",     panRateStr);

        // 6) CONTROLES DE LA BARRA INFERIOR GLOBAL
        const auto bb = botBar();

        g.setColour (juce::Colour (0xffe2e6ee)); g.setFont (font (12.f, true));
        g.drawText ("DUCKING (TOTAL)", juce::Rectangle<float> (bb.getX() + 14.f, bb.getY(), 132.f, bb.getHeight()), juce::Justification::centredLeft);
        drawSquareLed (g, duckLedRect(), juce::Colour (0xfff59e0b), val ("dkOn") > 0.5f);
        g.setColour (juce::Colour (0xfff2f4f8)); g.setFont (font (12.5f, true));
        g.drawText (juce::String (juce::roundToInt (dkS.getValue())) + " %",
                    juce::Rectangle<float> ((float) dkS.getRight() + 8.f, bb.getY(), 54.f, bb.getHeight()), juce::Justification::centredLeft);

        // Switch PARALLEL | SERIAL
        const bool ser = val ("ser") > 0.5f;
        const auto rs0 = routeSegRect (0), rs1 = routeSegRect (1);
        const juce::Rectangle<float> rStrip (rs0.getX(), rs0.getY(), rs1.getRight() - rs0.getX(), rs0.getHeight());
        g.setColour (juce::Colour (0xff14161a)); g.fillRoundedRectangle (rStrip, 4.f);
        g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawRoundedRectangle (rStrip, 4.f, 1.f);
        for (int k = 0; k < 2; ++k)
        {
            const auto seg = routeSegRect (k);
            const bool active = (k == 0 && ! ser) || (k == 1 && ser);
            if (active) { g.setColour (juce::Colour (0xfff59e0b).withAlpha (0.24f)); g.fillRoundedRectangle (seg.reduced (1.5f), 3.f); }
            g.setColour (active ? juce::Colour (0xffffd67a) : juce::Colour (0xff8a909d));
            g.setFont (font (10.f, true));
            g.drawText (k == 0 ? "PARALLEL" : "SERIAL", seg, juce::Justification::centred);
        }

        // Lectura BPM limpia (HOST sigue siempre a Cubase; sin botón duplicado SYNC DAW)
        g.setColour (juce::Colours::white.withAlpha (0.20f));
        g.drawVerticalLine ((int) rs1.getRight() + 14, bb.getY() + 10.f, bb.getBottom() - 10.f);
        const double shownBpm = globalBpm (u);
        g.setColour (juce::Colours::white); g.setFont (font (13.5f, true));
        g.drawText (juce::String (shownBpm, 1) + " BPM",
                    juce::Rectangle<float> (rs1.getRight() + 24.f, bb.getY(), 86.f, bb.getHeight()), juce::Justification::centredLeft);
    }

    // ---------------- Interacción con ratón (clics en pestañas, LEDs, botones, pantalla DUAL L/R, clip LED)
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pos = e.position;
        if (! rackBox().contains (pos)) { if (onClose) onClose(); return; }

        // Pestañas superiores (clic en LED = ON/OFF directo · clic en pestaña = seleccionar)
        for (int k = 0; k < 3; ++k)
        {
            if (tabLedRect (k).expanded (5.f).contains (pos))
            {
                uset (k, "on", uOn (k) ? 0.f : 1.f);
                repaint(); return;
            }
            if (tabRect (k).contains (pos))
            {
                if (activeTab != k)
                {
                    activeTab = k;
                    begin ("tab"); setVal ("tab", (float) k); end ("tab");
                    rebindUnit();
                }
                return;
            }
        }

        const int u = activeTab;

        // TAP
        if (tapBtnRect().contains (pos)) { tapNow(); return; }

        // HOST / BPM / MS
        for (int k = 0; k < 3; ++k)
            if (tbBtnRect (k).contains (pos)) { closeInlineEdit(); uset (u, "tb", (float) k); repaint(); return; }

        // Pantalla LED: arrastrar arriba/abajo edita directamente división o ms; clic abre menú / texto
        if (ledScreenRect().contains (pos))
        {
            closeInlineEdit();
            if (uMode (u) == 2) editSide = (pos.x < ledScreenRect().getCentreX()) ? 0 : 1;
            const bool rightSide = (uMode (u) == 2) && (editSide == 1);
            const bool isMs = (uTb (u) == 2);
            scrDrag = true; scrDragMoved = false; scrStartY = pos.y;
            scrParamKey = uid (u, isMs ? (rightSide ? "msR" : "msL") : (rightSide ? "dR" : "dL"));
            scrStartVal = val (scrParamKey.toRawUTF8());
            begin (scrParamKey.toRawUTF8());
            repaint (ledScreenRect().toNearestInt());
            return;
        }

        // Flechas ▲ / ▼
        if (stepBtnRect (0).contains (pos)) { stepDelay (+1, e.mods.isShiftDown()); return; }
        if (stepBtnRect (1).contains (pos)) { stepDelay (-1, e.mods.isShiftDown()); return; }

        // MODE 2x3: STEREO(0), DUAL L/R(1), ØL(2), PING PONG(3), LoFi(4), ØR(5)
        // PING PONG y DUAL L/R se activan y desactivan al volver a pulsarlos (al apagar vuelven a STEREO, como H-Delay)
        if (modeBtnRect (0).contains (pos)) { closeInlineEdit(); uset (u, "mode", 0.f); editSide = 0; repaint(); return; }
        if (modeBtnRect (1).contains (pos)) { closeInlineEdit(); const int nxt = (uMode (u) == 2) ? 0 : 2; uset (u, "mode", (float) nxt); if (nxt != 2) editSide = 0; repaint(); return; }
        if (modeBtnRect (2).contains (pos)) { uset (u, "iL", uval (u, "iL") > 0.5f ? 0.f : 1.f); repaint(); return; }
        if (modeBtnRect (3).contains (pos)) { closeInlineEdit(); const int nxt = (uMode (u) == 1) ? 0 : 1; uset (u, "mode", (float) nxt); editSide = 0; repaint(); return; }
        if (modeBtnRect (4).contains (pos)) { uset (u, "lo", uval (u, "lo") > 0.5f ? 0.f : 1.f); repaint(); return; }
        if (modeBtnRect (5).contains (pos)) { uset (u, "iR", uval (u, "iR") > 0.5f ? 0.f : 1.f); repaint(); return; }

        // ANALOG OFF | 1 | 2 | 3 | 4
        for (int k = 0; k < 5; ++k)
            if (analogSegRect (k).contains (pos)) { uset (u, "an", (float) k); repaint(); return; }

        // LED Clip (limpia el clip al hacer clic)
        if (clipLedRect().expanded (6.f).contains (pos) || meterRect().contains (pos)) { clipLatch = false; repaint(); return; }

        // LEDs ON/OFF de los 4 bloques FX
        static const char* fxOnId[4] = { "mdOn", "flOn", "blOn", "pnOn" };
        for (int k = 0; k < 4; ++k)
            if (fxLedRect (k).expanded (6.f).contains (pos)) { uset (u, fxOnId[k], uval (u, fxOnId[k]) > 0.5f ? 0.f : 1.f); repaint(); return; }

        // FILTERS LINK y AUTO PAN SYNC
        if (linkBtnRect().contains (pos))
        {
            uset (u, "flk", uval (u, "flk") > 0.5f ? 0.f : 1.f);
            lastHpNorm = hpK->valueToProportionOfLength (hpK->getValue());
            lastLpNorm = lpK->valueToProportionOfLength (lpK->getValue());
            repaint(); return;
        }
        if (panSyncBtnRect().contains (pos)) { uset (u, "ps",  uval (u, "ps")  > 0.5f ? 0.f : 1.f); rebindPanRateKnob(); repaint(); return; }

        // Barra inferior: DUCKING LED, PARALLEL/SERIAL
        if (duckLedRect().expanded (6.f).contains (pos)) { begin ("dkOn"); setVal ("dkOn", val ("dkOn") > 0.5f ? 0.f : 1.f); end ("dkOn"); repaint(); return; }
        if (routeSegRect (0).contains (pos)) { begin ("ser"); setVal ("ser", 0.f); end ("ser"); repaint(); return; }
        if (routeSegRect (1).contains (pos)) { begin ("ser"); setVal ("ser", 1.f); end ("ser"); repaint(); return; }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! scrDrag) return;
        const float dy = scrStartY - e.position.y;
        if (std::abs (dy) > 3.f) scrDragMoved = true;
        if (! scrDragMoved) return;
        const int u = activeTab;
        if (uTb (u) == 2)
        {
            // Arrastre suave en ms (Shift = fino 1 ms; normal = escala musical)
            const float next = e.mods.isShiftDown()
                ? juce::jlimit (1.f, 3500.f, std::round (scrStartVal + dy * 0.5f))
                : juce::jlimit (1.f, 3500.f, (float) std::round (scrStartVal * std::pow (2.0, (double) dy / 120.0)));
            setVal (scrParamKey.toRawUTF8(), next);
        }
        else
        {
            const int step = juce::roundToInt (dy / 14.f);
            const int next = juce::jlimit (0, 16, juce::roundToInt (scrStartVal) + step);
            setVal (scrParamKey.toRawUTF8(), (float) next);
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (tapDown) { tapDown = false; repaint (tapBtnRect().expanded (8.f).toNearestInt()); }
        if (scrDrag)
        {
            end (scrParamKey.toRawUTF8());
            scrDrag = false;
            if (! scrDragMoved) openScreenPickerOrEdit (editSide);
        }
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (ledScreenRect().contains (e.position) && std::abs (wheel.deltaY) > 0.001f)
        {
            if (uMode (activeTab) == 2) editSide = (e.position.x < ledScreenRect().getCentreX()) ? 0 : 1;
            stepDelay (wheel.deltaY > 0.f ? +1 : -1, e.mods.isShiftDown());
            return;
        }
        AdvWin::mouseWheelMove (e, wheel);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto pos = e.position;
        if (ledScreenRect().contains (pos)) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); return; }
        bool overBtn = tapBtnRect().contains (pos) || stepBtnRect (0).contains (pos) || stepBtnRect (1).contains (pos)
                    || linkBtnRect().contains (pos) || panSyncBtnRect().contains (pos)
                    || duckLedRect().expanded (6.f).contains (pos)
                    || routeSegRect (0).contains (pos) || routeSegRect (1).contains (pos)
                    || clipLedRect().expanded (6.f).contains (pos);
        for (int k = 0; k < 3 && ! overBtn; ++k) overBtn = tabRect (k).contains (pos) || tbBtnRect (k).contains (pos);
        for (int k = 0; k < 6 && ! overBtn; ++k) overBtn = modeBtnRect (k).contains (pos);
        for (int k = 0; k < 5 && ! overBtn; ++k) overBtn = analogSegRect (k).contains (pos);
        for (int k = 0; k < 4 && ! overBtn; ++k) overBtn = fxLedRect (k).expanded (6.f).contains (pos);
        setMouseCursor (overBtn ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void tickAdv() override
    {
        // Sincroniza si algún parámetro se movió desde automatización o tarjeta
        const int u = activeTab;
        const bool pSync = uval (u, "ps") > 0.5f;
        if (pSync != boundPanSync) rebindPanRateKnob();

        // Medidor L/R vivo (solo repinta si el nivel cambió de verdad)
        const float pL = proc.acdPkL[inst].exchange (0.f);
        const float pR = proc.acdPkR[inst].exchange (0.f);
        const float oldL = meterL, oldR = meterR;
        const bool oldClip = clipLatch;
        meterL = std::max (pL, meterL * 0.84f); if (meterL < 0.0005f) meterL = 0.f;
        meterR = std::max (pR, meterR * 0.84f); if (meterR < 0.0005f) meterR = 0.f;
        if (pL >= 0.99f || pR >= 0.99f) clipLatch = true;
        if (std::abs (meterL - oldL) > 0.002f || std::abs (meterR - oldR) > 0.002f || clipLatch != oldClip)
            repaint (meterRect().expanded (10.f, 24.f).toNearestInt());

        if (tapFlash > 0.f)
        {
            tapFlash = std::max (0.f, tapFlash - 0.14f);
            repaint (tapBtnRect().expanded (8.f).toNearestInt());
            repaint (ledScreenRect().toNearestInt());
        }
    }

    std::unique_ptr<juce::Slider> fbK, mixK, outK;
    std::unique_ptr<juce::Slider> modDepK, modRateK, hpK, lpK, blurK, panAmtK, panRateK;
    std::unique_ptr<SA> fbA, mixA, outA;
    std::unique_ptr<SA> modDepA, modRateA, hpA, lpA, blurA, panAmtA, panRateA;
    std::unique_ptr<juce::TextEditor> msEdit;
    juce::Slider dkS; std::unique_ptr<SA> dkSA;
    juce::Image bgCache[3]; juce::Rectangle<int> cacheBounds;

    int activeTab = 0, editSide = 0;
    bool boundPanSync = true, linking = false, linkDragActive = false, clipLatch = false, tapDown = false;
    bool scrDrag = false, scrDragMoved = false;
    float scrStartY = 0.f, scrStartVal = 0.f; juce::String scrParamKey;
    double linkAnchorHp = 0.0, linkAnchorLp = 1.0, lastHpNorm = 0.0, lastLpNorm = 1.0;
    float meterL = 0.f, meterR = 0.f, tapFlash = 0.f;
    std::vector<double> taps;
};

// ================================================================ ECHOLOGY · 3 DELAY (línea de tiempo + tres motores)
class EchoAdv : public AdvWin
{
public:
    EchoAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Echo, i, juce::String::fromUTF8 ("ECHO  ·  3 DELAYS"), std::move (c))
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
        for (int m = 0; m < 2; ++m) { auto* b = modeB.add (new juce::TextButton (m ? "PARALLEL" : "SERIAL")); addAndMakeVisible (b); b->setClickingTogglesState (false); b->getProperties().set ("col", (juce::int64) 0xff22d3ee);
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
        const char* nm[3] = { "SLAPBACK", "STEREO", "LONG" }; const char* sub[3] = { "SHORT ECHO", "PING-PONG", "LONG ECHO" };
        for (int e = 0; e < 3; ++e)
        {
            const auto c = card (e).toFloat(); const auto ec = engCol (e); const bool on = pw[e]->getToggleState(); glowCard (g, c, ec, on);
            g.setColour (on ? ui::text() : ui::dim()); g.setFont (font (21, true)); g.drawText (nm[e], c.withHeight (40).withTrimmedTop (8), juce::Justification::centred);
            g.setColour (ec.withAlpha (on ? 0.9f : 0.4f)); g.setFont (font (11.5f, true)); g.drawText (sub[e], c.withY (c.getY() + 34).withHeight (16), juce::Justification::centred);
            // selector de tiempo
            const auto ab = arrows[e * 2]->getBounds(), bb = arrows[e * 2 + 1]->getBounds(); const juce::Rectangle<float> disp ((float) ab.getRight() + 6, (float) ab.getY(), (float) (bb.getX() - ab.getRight() - 12), (float) ab.getHeight());
            g.setColour (juce::Colour (0xff050607)); g.fillRoundedRectangle (disp, 8); g.setColour (ec.withAlpha (0.4f)); g.drawRoundedRectangle (disp, 8, 1);
            const juce::String n (e + 1); const float fr = val (("tm" + n).toRawUTF8()); const auto lab = echoTimes (e)[juce::roundToInt (val (("t" + n).toRawUTF8()))];
            g.setColour (ec.brighter (0.3f)); g.setFont (font (20, true)); g.drawText (fr >= 20 ? juce::String::fromUTF8 ("FREE · ") + msS (fr) : lab, disp, juce::Justification::centred);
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
        g.drawText (juce::String::fromUTF8 (ser ? "SERIAL: each delay feeds the next  ·  " : "") + juce::String::fromUTF8 ("drag the first echo: free time · double-click: back to the list"), r.withHeight (14), juce::Justification::centredRight);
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

// interruptor de palanca (bat switch) para los equipos: arriba = encendido
class BatSwitch : public juce::Button
{
public:
    BatSwitch() : juce::Button ("sw") { setClickingTogglesState (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool hl, bool) override
    {
        const auto r = getLocalBounds().toFloat(); const auto c = r.getCentre(); const float nr = juce::jmin (r.getWidth(), r.getHeight()) * 0.2f;
        // tuerca hexagonal
        juce::Path hex; for (int k = 0; k < 6; ++k) { const float a = juce::MathConstants<float>::pi / 3 * (float) k + 0.52f; const juce::Point<float> p (c.x + nr * 1.25f * std::cos (a), c.y + nr * 1.25f * std::sin (a)); k ? hex.lineTo (p) : hex.startNewSubPath (p); } hex.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 6, { 1, 2 }).drawForPath (g, hex);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9eaed), c.x - nr, c.y - nr, juce::Colour (0xff7b7e85), c.x + nr, c.y + nr, false)); g.fillPath (hex);
        g.setColour (juce::Colour (0xff2a2b2f)); g.fillEllipse (c.x - nr * 0.62f, c.y - nr * 0.62f, nr * 1.24f, nr * 1.24f);
        // palanca
        const bool up = getToggleState(); const float L = juce::jmin (r.getHeight() * 0.42f, nr * 3.2f), dir = up ? -1.f : 1.f;
        juce::Path lever; lever.startNewSubPath (c.x - nr * 0.32f, c.y); lever.lineTo (c.x - nr * 0.5f, c.y + dir * L); lever.lineTo (c.x + nr * 0.5f, c.y + dir * L); lever.lineTo (c.x + nr * 0.32f, c.y); lever.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.4f), 5, { 2, up ? 3 : 1 }).drawForPath (g, lever);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - nr * 0.5f, c.y, juce::Colour (0xff8d9097), c.x + nr * 0.5f, c.y, false)); g.fillPath (lever);
        g.setColour (juce::Colour (0xfff4f5f7)); g.fillEllipse (c.x - nr * 0.62f, c.y + dir * L - nr * 0.45f, nr * 1.24f, nr * 0.9f);
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.drawEllipse (c.x - nr * 0.62f, c.y + dir * L - nr * 0.45f, nr * 1.24f, nr * 0.9f, 0.8f);
        if (hl) { g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillEllipse (r.reduced (2)); }
    }
};

// ================================================================ DUAL COMP · dos equipos clásicos (FET arriba, OPTO abajo)
class DualAdv : public AdvWin
{
public:
    DualAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Dual, i, juce::String::fromUTF8 ("DUAL  ·  FET + OPTO"), std::move (c))
    {
        custom = true; hint = juce::String::fromUTF8 ("The signal goes through the FET first, then the OPTO · on each VU choose what to see: input, reduction or output");
        const auto ink = juce::Colour (0xff1d1d20);
        input = &mk ("fIn", ink, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        atk = &mk ("fAtk", ink, [] (double v) { return v < 1 ? juce::String (juce::roundToInt (v * 1000)) + juce::String::fromUTF8 (" µs") : juce::String (v, 1) + " ms"; });
        rel = &mk ("fRel", ink, [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000, 2) + " s"; });
        ratio = &mk ("fRat", ink, [] (double v) { return echoTimes (8)[juce::roundToInt (v)]; });
        out = &mk ("out", ink, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        for (auto* s : { input, atk, rel, out }) s->getProperties().set ("hw", 4);
        ratio->getProperties().set ("hw", 5); ratio->setRotaryParameters (juce::MathConstants<float>::pi * 1.55f, juce::MathConstants<float>::pi * 2.45f, true);
        peak = &mk ("oPk", ink, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        emph = &mk ("oGain", ink, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; });   // GAIN (como en un LA-2A)
        for (auto* s : { peak, emph }) s->getProperties().set ("hw", 3);
        mix = &mk ("amt", col, pct0); sc = &mk ("scHp", col, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v) + " Hz"; });
        for (auto* s : { mix, sc }) s->getProperties().set ("hw", 4);
        const char* sw[3] = { "fOn", "oOn", "oLim" };
        for (int k = 0; k < 3; ++k) { addAndMakeVisible (bat[k]); batA[k] = std::make_unique<BA> (proc.apvts, pid (T, inst, sw[k]), bat[k]); bat[k].onStateChange = [this] { repaint(); }; }
        bat[2].setTooltip ("Up: LIMIT · down: COMPRESS");
        for (int u = 0; u < 2; ++u) for (int m = 0; m < 3; ++m)
        {
            auto* b = meterB.add (new juce::TextButton (m == 0 ? "IN" : m == 1 ? "GR" : "OUT")); addAndMakeVisible (b); b->setClickingTogglesState (false); b->getProperties().set ("meter", 1);
            b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff141518)); b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff2b2d33));
            b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff8a8d95)); b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
            b->onClick = [this, u, m] { meterMode[u] = m; for (int k = 0; k < 3; ++k) meterB[u * 3 + k]->setToggleState (k == m, juce::dontSendNotification); repaint(); };
            b->setToggleState (m == 1, juce::dontSendNotification);
        }
    }
    // para la prueba automática de controles
    juce::Button& sw (int k) { return bat[k]; }
    juce::TextButton& meterBtn (int u, int m) { return *meterB[u * 3 + m]; }
    int mode (int u) const { return meterMode[u]; }

private:
    juce::Rectangle<int> unit (int k) const
    {
        const auto p = panel(); const int top = p.getY() + 62, avail = p.getBottom() - 14 - top, h3 = 92, h1 = juce::jmin (250, (avail - h3 - 24) / 2);
        return k == 0 ? juce::Rectangle<int> (p.getX() + 30, top, p.getWidth() - 60, h1) : k == 1 ? juce::Rectangle<int> (p.getX() + 30, top + h1 + 12, p.getWidth() - 60, h1)
                      : juce::Rectangle<int> (p.getX() + 30, top + 2 * h1 + 24, p.getWidth() - 60, h3);
    }
    // FET: panel claro a la izquierda · sección oscura del medidor · panel claro con OUTPUT a la derecha
    juce::Rectangle<float> fetMeterSec() const { const auto u = unit (0).toFloat(); const float w = juce::jmin (420.f, u.getWidth() * 0.3f); return { u.getRight() - kEar - 230 - w, u.getY(), w, u.getHeight() }; }
    juce::Rectangle<float> vu (int k) const
    {
        if (k == 0) { const auto s = fetMeterSec(); const float h = s.getHeight() - 90, w = juce::jmin (s.getWidth() - 50, h * 1.9f); return { s.getCentreX() - w / 2, s.getY() + 22, w, h }; }
        const auto u = unit (1).toFloat(); const float h = u.getHeight() - 106, w = h * 1.9f; return { u.getCentreX() - w / 2, u.getY() + 40, w, h };
    }
    void layoutCustom() override
    {
        {   // FET
            const auto u = unit (0); const int cy = u.getCentreY() + 2, big = juce::jmin (u.getHeight() - 116, 140), sm = 0;
            const int x0 = u.getX() + kEar + 30; bat[0].setBounds (x0, cy - 34, 40, 68); (void) sm;
            input->setBounds (x0 + 90, cy - big / 2 - 8, big, big);
            const int s2 = juce::jmin (88, big - 40); atk->setBounds (input->getRight() + 60, cy - s2 / 2 - 8, s2, s2); rel->setBounds (atk->getRight() + 50, cy - s2 / 2 - 8, s2, s2);
            const int rs = juce::jmin (u.getHeight() - 120, 110); ratio->setBounds (rel->getRight() + 60, cy - rs / 2 - 8, rs, rs);
            const auto ms = fetMeterSec(); const auto v = vu (0); const int bw = (int) juce::jmin (70.f, v.getWidth() / 3 - 4);
            for (int m = 0; m < 3; ++m) meterB[m]->setBounds ((int) v.getCentreX() - bw * 3 / 2 - 4 + m * (bw + 4), (int) v.getBottom() + 16, bw, 28);
            out->setBounds ((int) ms.getRight() + 115 - big / 2, cy - big / 2 - 8, big, big);
        }
        {   // OPTO
            const auto u = unit (1); const int cy = u.getCentreY() + 2, big = juce::jmin (u.getHeight() - 116, 140); const auto v = vu (1);
            const int x0 = u.getX() + kEar + 60; bat[2].setBounds (x0, cy - 36, 44, 72); bat[1].setBounds (x0 + 110, cy - 36, 44, 72);
            emph->setBounds ((int) v.getX() - 70 - big, cy - big / 2 - 8, big, big); peak->setBounds ((int) v.getRight() + 70, cy - big / 2 - 8, big, big);
            const int bw = (int) juce::jmin (70.f, v.getWidth() / 3 - 4); for (int m = 0; m < 3; ++m) meterB[3 + m]->setBounds ((int) v.getCentreX() - bw * 3 / 2 - 4 + m * (bw + 4), (int) v.getBottom() + 14, bw, 28);
        }
        {   // GENERAL
            const auto u = unit (2); const int s = juce::jmin (56, u.getHeight() - 40), y = u.getCentreY() - s / 2 + 8, x0 = u.getX() + kEar + 40;
            mix->setBounds (x0, y, s, s); sc->setBounds (x0 + 260, y, s, s);
        }
    }
    void paintCustom (juce::Graphics& g) override
    {
        const auto ink = juce::Colour (0xff1d1d20);
        // ---- FET
        const auto u0 = unit (0).toFloat(); faceplate (g, u0, Cream, juce::String::fromUTF8 ("DONATELLO  ·  FET LIMITING AMPLIFIER"));
        { const auto ms = fetMeterSec(); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4250), 0, ms.getY(), juce::Colour (0xff1f242c), 0, ms.getBottom(), false)); g.fillRect (ms.reduced (0, 1));
          g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawVerticalLine ((int) ms.getX(), ms.getY() + 1, ms.getBottom() - 1); g.drawVerticalLine ((int) ms.getRight() - 1, ms.getY() + 1, ms.getBottom() - 1);
          g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawVerticalLine ((int) ms.getX() + 1, ms.getY() + 1, ms.getBottom() - 1); }
        swLabel (g, bat[0], "ON", "OFF", ink);
        scale (g, input, { "-20", "-10", "0", "+10", "+20" }, ink, true); label (g, input, "INPUT", ink, 14);
        scale (g, atk, { "1", "2", "3", "4", "5", "6", "7" }, ink, false); label (g, atk, "ATTACK", ink, 11);
        scale (g, rel, { "1", "2", "3", "4", "5", "6", "7" }, ink, false); label (g, rel, "RELEASE", ink, 11);
        scale (g, ratio, { "4", "8", "12", "20", "ALL" }, ink, true); label (g, ratio, "RATIO", ink, 14);
        scale (g, out, { "-18", "-9", "0", "+9", "+18" }, ink, true); label (g, out, "OUTPUT", ink, 14);
        drawVU (g, vu (0), 0);
        // ---- OPTO
        const auto u1 = unit (1).toFloat(); faceplate (g, u1, Cream, juce::String::fromUTF8 ("DONATELLO  ·  OPTICAL LEVELING AMPLIFIER"));
        swLabel (g, bat[2], "LIMIT", "COMPRESS", ink); swLabel (g, bat[1], "ON", "OFF", ink);
        scale (g, emph, { "-6", "0", "+6", "+12", "+18", "+24" }, ink, true); label (g, emph, "GAIN", ink, 14);
        scale (g, peak, { "0", "10", "20", "30", "40", "50", "60", "70", "80", "90", "100" }, ink, true); label (g, peak, "PEAK REDUCTION", ink, 14);
        { const auto v = vu (1).expanded (14); g.setColour (juce::Colour (0xff111113)); g.fillRoundedRectangle (v, 6); g.setColour (juce::Colours::black); g.drawRoundedRectangle (v, 6, 2.f); }
        drawVU (g, vu (1), 1);
        // ---- GENERAL
        faceplate (g, unit (2).toFloat(), Black, "GENERAL");
        const auto wh = juce::Colours::white.withAlpha (0.9f);
        for (auto [s, t] : { std::pair<juce::Slider*, const char*> { mix, "MIX" }, { sc, "SIDECHAIN HPF" } })
        { const auto b = s->getBounds().toFloat(); g.setColour (wh); g.setFont (font (12, true)); g.drawText (t, juce::Rectangle<float> (b.getRight() + 14, b.getY() + 6, 180, 16), juce::Justification::centredLeft);
          g.setColour (juce::Colour (0xffffc46b)); g.setFont (font (12)); g.drawText (s->getTextFromValue (s->getValue()), juce::Rectangle<float> (b.getRight() + 14, b.getY() + 26, 180, 16), juce::Justification::centredLeft); }
    }
    // número de escala alrededor de una perilla (posiciones repartidas en el recorrido)
    void scale (juce::Graphics& g, juce::Slider* s, std::initializer_list<const char*> labs, juce::Colour c, bool big)
    {
        const auto b = s->getBounds().toFloat(); const auto ctr = b.getCentre(); const auto rp = s->getRotaryParameters(); const int n = (int) labs.size();
        const float rT = b.getWidth() / 2 + (big ? 4.f : 2.f), rN = b.getWidth() / 2 + (big ? 16.f : 11.f); g.setFont (font (big ? 12.f : 10.f, true)); int k = 0;
        for (auto* t : labs)
        {
            const float a = rp.startAngleRadians + (rp.endAngleRadians - rp.startAngleRadians) * (float) k / (float) juce::jmax (1, n - 1); ++k;
            g.setColour (c.withAlpha (0.85f)); g.fillEllipse (ctr.x + rT * std::sin (a) - 1.6f, ctr.y - rT * std::cos (a) - 1.6f, 3.2f, 3.2f);
            g.drawText (t, juce::Rectangle<float> (ctr.x + rN * std::sin (a) - 16, ctr.y - rN * std::cos (a) - 7, 32, 14), juce::Justification::centred);
        }
    }
    void label (juce::Graphics& g, juce::Slider* s, const char* t, juce::Colour c, float h)
    {
        const auto b = s->getBounds().toFloat(); g.setColour (c); g.setFont (font (h, true)); g.drawText (t, b.withY (b.getBottom() + (h > 12 ? 14 : 8)).withHeight (h + 4).expanded (50, 0), juce::Justification::centred);
        const auto vr = juce::Rectangle<float> (b.getCentreX() - 34, b.getBottom() + (h > 12 ? 32 : 22), 68, 15); g.setColour (juce::Colour (0xff121214).withAlpha (0.88f)); g.fillRoundedRectangle (vr, 3);
        g.setColour (juce::Colour (0xffffc46b)); g.setFont (font (10.5f)); g.drawText (s->getTextFromValue (s->getValue()), vr, juce::Justification::centred);
    }
    static void swLabel (juce::Graphics& g, juce::Button& b, const char* up, const char* dn, juce::Colour c)
    {
        const auto r = b.getBounds().toFloat(); g.setColour (c); g.setFont (font (11.5f, true));
        g.drawText (up, r.withY (r.getY() - 18).withHeight (16).expanded (50, 0), juce::Justification::centred); g.drawText (dn, r.withY (r.getBottom() + 2).withHeight (16).expanded (50, 0), juce::Justification::centred);
    }
    // VU retroiluminado con escala real y botones IN / GR / OUT
    void drawVU (juce::Graphics& g, juce::Rectangle<float> r, int u)
    {
        { juce::Path sh; sh.addRoundedRectangle (r, 5); juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 12, { 0, 4 }).drawForPath (g, sh); }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26272b), 0, r.getY(), juce::Colour (0xff09090a), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, 5);
        const auto face = r.reduced (9);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff0b8), face.getCentreX(), face.getBottom() - face.getHeight() * 0.1f, juce::Colour (0xffb98c3e), face.getX(), face.getY(), true)); g.fillRect (face);   // retroiluminación cálida
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (face.toNearestInt());
          const juce::Point<float> pv (face.getCentreX(), face.getBottom() + face.getHeight() * 0.45f); const float R = face.getHeight() * 1.25f, a0 = -0.72f, a1 = 0.72f;
          static const float dbs[11] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 }, fr[11] = { 0, 0.22f, 0.33f, 0.43f, 0.56f, 0.63f, 0.71f, 0.78f, 0.85f, 0.92f, 1.0f };
          auto angOf = [&] (float db) { if (db <= dbs[0]) return a0; for (int k = 1; k < 11; ++k) if (db <= dbs[k]) { const float t = (db - dbs[k - 1]) / (dbs[k] - dbs[k - 1]); return a0 + (a1 - a0) * (fr[k - 1] + (fr[k] - fr[k - 1]) * t); } return a1; };
          const auto ink = juce::Colour (0xff2b2416), red = juce::Colour (0xffb3241a);
          { juce::Path arc; arc.addCentredArc (pv.x, pv.y, R * 0.78f, R * 0.78f, 0, a0, angOf (0), true); g.setColour (ink); g.strokePath (arc, juce::PathStrokeType (1.3f));
            juce::Path rd; rd.addCentredArc (pv.x, pv.y, R * 0.8f, R * 0.8f, 0, angOf (0), a1, true); g.setColour (red); g.strokePath (rd, juce::PathStrokeType (face.getHeight() * 0.06f)); }
          g.setFont (font (juce::jmax (10.f, face.getHeight() * 0.1f), true));
          for (int k = 0; k < 11; ++k)
          {
              const float a = angOf (dbs[k]); const bool lab = k != 5; g.setColour (dbs[k] > 0 ? red : ink);
              g.drawLine (pv.x + R * 0.78f * std::sin (a), pv.y - R * 0.78f * std::cos (a), pv.x + R * 0.88f * std::sin (a), pv.y - R * 0.88f * std::cos (a), 1.5f);
              if (lab) g.drawText ((dbs[k] > 0 ? "+" : "") + juce::String ((int) dbs[k]), juce::Rectangle<float> (pv.x + R * 0.97f * std::sin (a) - 16, pv.y - R * 0.97f * std::cos (a) - 8, 32, 16), juce::Justification::centred);
          }
          // escala de porcentaje debajo (como los VU de época)
          g.setFont (font (juce::jmax (8.5f, face.getHeight() * 0.075f))); g.setColour (ink.withAlpha (0.8f));
          for (int pc : { 0, 20, 40, 60, 80, 100 }) { const float db = pc == 0 ? -20.f : 20.f * std::log10 (pc / 100.f); const float a = angOf (db);
              g.drawText (juce::String (pc), juce::Rectangle<float> (pv.x + R * 0.67f * std::sin (a) - 14, pv.y - R * 0.67f * std::cos (a) - 7, 28, 14), juce::Justification::centred); }
          const juce::String md = meterMode[u] == 0 ? "IN" : meterMode[u] == 1 ? "GR" : "OUT";
          g.setColour (ink); g.setFont (font (face.getHeight() * 0.13f, true)); g.drawText ("VU", juce::Rectangle<float> (face.getX() + 8, face.getY() + 4, 50, face.getHeight() * 0.16f), juce::Justification::centredLeft);
          g.setFont (font (juce::jmax (9.f, face.getHeight() * 0.075f), true)); g.drawText (juce::String::fromUTF8 (u ? "OPTO · " : "FET · ") + md, juce::Rectangle<float> (face.getRight() - 120, face.getY() + 4, 112, face.getHeight() * 0.16f), juce::Justification::centredRight);
          const float shown = needle[u]; const float a = angOf (shown);
          g.setColour (juce::Colours::black.withAlpha (0.2f)); g.drawLine (pv.x + 3, pv.y, pv.x + 3 + R * 0.93f * std::sin (a), pv.y - R * 0.93f * std::cos (a), 2.2f);
          g.setColour (juce::Colour (0xffc0261c)); g.drawLine (pv.x, pv.y, pv.x + R * 0.93f * std::sin (a), pv.y - R * 0.93f * std::cos (a), 1.8f);
          g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.3f), 0, face.getY(), juce::Colours::transparentWhite, 0, face.getY() + face.getHeight() * 0.4f, false)); g.fillRect (face);   // cristal
          g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), face.getX(), 0, juce::Colours::transparentBlack, face.getX() + 24, 0, false)); g.fillRect (face.withWidth (24));   // sombra interior
        }
        g.setColour (juce::Colours::black); g.drawRect (face, 1.5f);
        // lectura exacta
        const float v = reading (u); const auto rd = juce::Rectangle<float> (r.getRight() - 86, r.getBottom() - 24, 80, 16);
        g.setColour (juce::Colour (0xff050506).withAlpha (0.85f)); g.fillRoundedRectangle (rd, 3); g.setColour (juce::Colour (0xffffb35c)); g.setFont (font (10.5f, true));
        g.drawText (meterMode[u] == 1 ? "-" + juce::String (v, 1) + " dB" : juce::String (v, 1) + " dBFS", rd, juce::Justification::centred);
    }
    float reading (int u) const
    {
        if (meterMode[u] == 1) return u ? ov : fv;
        if (meterMode[u] == 0) return u ? lvlMid : lvlIn;    // entrada del FET / entrada del OPTO (≈ salida del FET)
        return u ? lvlOut : lvlMid;
    }
    float needleTarget (int u) const
    {
        if (meterMode[u] == 1) return -(u ? ov : fv);
        return reading (u) + 18.f;   // 0 VU = −18 dBFS RMS
    }
    void tickAdv() override
    {
        const float a = proc.grFet[inst].load(), b = proc.grOpto[inst].load(); fv += (a - fv) * (a > fv ? 0.5f : 0.15f); ov += (b - ov) * (b > ov ? 0.35f : 0.1f);
        const float ti = proc.dcIn[inst].load(), to = proc.dcOut[inst].load() + val ("out"); lvlIn += (ti - lvlIn) * 0.25f; lvlOut += (to - lvlOut) * 0.25f;
        lvlMid = juce::jlimit (-90.f, 6.f, lvlIn - fv);   // salida del FET ≈ entrada − reducción del FET
        for (int u = 0; u < 2; ++u) needle[u] += (needleTarget (u) - needle[u]) * 0.3f;   // aguja con inercia (~300 ms)
        repaint (vu (0).expanded (16).toNearestInt()); repaint (vu (1).expanded (16).toNearestInt());
    }
    juce::Slider *input = nullptr, *atk = nullptr, *rel = nullptr, *ratio = nullptr, *out = nullptr, *peak = nullptr, *emph = nullptr, *mix = nullptr, *sc = nullptr;
    BatSwitch bat[3]; std::unique_ptr<BA> batA[3]; juce::OwnedArray<juce::TextButton> meterB; int meterMode[2] { 1, 1 };
    float fv = 0, ov = 0, lvlIn = -60, lvlOut = -60, lvlMid = -60, needle[2] { 0, 0 };
};

// ================================================================ SILK (de-esser)
class SilkAdv : public AdvWin
{
public:
    SilkAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Silk, i, juce::String::fromUTF8 ("SILK  ·  ADVANCED DE-ESSER"), std::move (c))
    {
        hint = juce::String::fromUTF8 ("Drag the band to pick the frequency · the curve shows how much is being reduced right now");
        const int d = section (juce::String::fromUTF8 ("DETECTION"), 3, Silver), y = section (juce::String::fromUTF8 ("DYNAMICS"), 5, Silver), m = section ("MUTE S MODE", 2, Silver);
        knob (d, "freq", "FREQ", [] (double v) { return hzS (v); }); knob (d, "thr", "THRESHOLD", [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true);
        knob (d, "bw", "WIDTH", [] (double v) { return juce::String::fromUTF8 ("×") + juce::String (v, 2); });
        knob (y, "amt", "AMOUNT", pct0); knob (y, "rng", "RANGE", [] (double v) { return v < 0 ? juce::String ("AUTO") : juce::String (v, 1) + " dB"; });
        knob (y, "atk", "ATTACK", [] (double v) { return juce::String (v, 2) + " ms"; }); knob (y, "rel", "RELEASE", [] (double v) { return juce::String (v, v < 100 ? 1 : 0) + " ms"; });
        toggle (y, "wide", "WIDE");
        knob (m, "mix", "S MIX", pct0); knob (m, "hold", "HOLD", [] (double v) { return juce::String (v, 1) + " ms"; });
        hist.assign (180, 0.f);
    }

private:
    void tickAdv() override { const float g = proc.grSilkA[inst].exchange (0.f); gr = g > gr ? g : std::max (g, gr - 0.5f); hist.erase (hist.begin()); hist.push_back (gr); repaint (graph().toNearestInt()); }
    static float sx (juce::Rectangle<float> r, double f) { return r.getX() + r.getWidth() * (float) (std::log (f / 500) / std::log (40.0)); }   // 500 Hz … 20 kHz
    float dbY (juce::Rectangle<float> r, double db) const { return r.getY() + 10 + (r.getHeight() - 26) * (float) juce::jlimit (0.0, 1.0, -db / 24.0); }
    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto top = r.withTrimmedBottom (r.getHeight() * 0.32f), bot = r.withTrimmedTop (r.getHeight() * 0.72f);
        g.setFont (font (10)); for (double f : { 1000.0, 2000.0, 3000.0, 5000.0, 7000.0, 10000.0, 15000.0 }) { const float x = sx (top, f); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) x, top.getY(), top.getBottom());
            g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (hzS (f), juce::Rectangle<float> (x - 20, top.getBottom() - 14, 40, 14), juce::Justification::centred); }
        for (int db : { 0, -6, -12, -18 }) { const float y = dbY (top, db); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawHorizontalLine ((int) y, top.getX(), top.getRight()); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (juce::String (db) + " dB", juce::Rectangle<float> (top.getRight() - 46, y - 13, 44, 12), juce::Justification::right); }
        const double f0 = val ("freq"), fc = juce::jlimit (1500.0, 15000.0, f0 * 0.6 / std::sqrt (std::max (0.25, (double) val ("bw"))));   // repisa del modo DINÁMICO
        const double gnow = std::pow (10.0, -gr / 20.0), shown = val ("mode") > 0.5f ? 1.0 : juce::jmin (gnow, std::pow (10.0, -(val ("rng") < 0 ? 4.0 + 16.0 * val ("amt") / 100.0 : val ("rng")) / 20.0));
        auto curve = [&] (double gl) { juce::Path p; for (int i = 0; i <= 200; ++i) { const double f = 500 * std::pow (40.0, i / 200.0); double db;
                if (val ("wide") > 0.5f) db = 20 * std::log10 (gl); else { const double u2 = (f / fc) * (f / fc), v = std::sqrt (gl); db = 2 * 10 * std::log10 ((1 + v * v * u2) / (1 + u2)); }
                const float x = sx (top, f), y = dbY (top, db); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); } return p; };
        juce::Path maxC = curve (shown), now = curve (gnow); const float dash[2] = { 5, 4 }; juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, maxC, dash, 2); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillPath (d);
        glowStroke (g, now, juce::Colour (0xffec4899), 2.4f, 14);
        const float xs = sx (top, f0); g.setColour (juce::Colours::white.withAlpha (hover || drag ? 0.9f : 0.6f)); g.drawVerticalLine ((int) xs, top.getY() + 18, top.getBottom() - 14);
        g.setColour (juce::Colours::white); g.fillEllipse (xs - 6, top.getY() + 12, 12, 12); g.setFont (font (11, true)); g.drawText (hzS (f0) + " Hz", juce::Rectangle<float> (xs + 10, top.getY() + 11, 80, 14), juce::Justification::left);
        // historial de reducción
        g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (bot, 6);
        juce::Path h; for (size_t i = 0; i < hist.size(); ++i) { const float x = bot.getX() + bot.getWidth() * (float) i / (float) (hist.size() - 1), y = bot.getY() + 4 + (bot.getHeight() - 8) * juce::jlimit (0.f, 1.f, hist[i] / 18.f); i ? h.lineTo (x, y) : h.startNewSubPath (x, y); }
        glowStroke (g, h, juce::Colour (0xffec4899), 1.8f, 8);
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String::fromUTF8 ("REDUCTION  -") + juce::String (gr, 1) + " dB", bot.reduced (8, 4), juce::Justification::topRight);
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
        case Type::Delay:  return std::make_unique<DelayAdv> (p, inst, std::move (close));
        case Type::Dual:   return std::make_unique<DualAdv> (p, inst, std::move (close));
        case Type::Silk:   return std::make_unique<SilkAdv> (p, inst, std::move (close));
        default:           return nullptr;
    }
}

} // namespace ui
