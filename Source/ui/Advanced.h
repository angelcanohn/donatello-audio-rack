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
    juce::Rectangle<float> graph() const { const auto p = panel(), s = strip(); return juce::Rectangle<int> (p.getX() + 20, p.getY() + 60, p.getWidth() - 40, s.getY() - p.getY() - 74).toFloat(); }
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

// ================================================================ TRIPLE SPACE (estilo Pro-R)
class TripleAdv : public AdvWin
{
public:
    TripleAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Triple, i, juce::String::fromUTF8 ("TRIPLE SPACE  ·  REVERB AVANZADA"), std::move (c))
    {
        hint = juce::String::fromUTF8 ("Arrastra los puntos: DECAY (centro) · graves · agudos · LOW/HIGH CUT  ·  doble clic: valor por defecto");
        const int sp = section ("ESPACIO", 5, Navy), ch = section (juce::String::fromUTF8 ("CARÁCTER"), 4, Navy), de = section ("DECAY EQ", 2, Navy), eq = section ("EQ DE LA REVERB", 3, Navy), stp = section (juce::String::fromUTF8 ("ESTÉREO · DUCK"), 3, Navy);
        knob (sp, "dec", "DECAY", [this] (double v) { return juce::String (midRT (v), 1) + " s"; });
        knob (sp, "pre", "PRE-DELAY", [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; });
        knob (sp, "size", "SIZE", pct0); knob (sp, "dist", "DISTANCE", pct0); knob (sp, "amt", "MIX", pct0);
        knob (ch, "rm", "ROOM", pct0); knob (ch, "pl", "PLATE", pct0); knob (ch, "hl", "HALL", pct0); knob (ch, "er", "EARLY REFL.", pct0);
        knob (de, "dLo", "GRAVES", [] (double v) { return juce::String::fromUTF8 ("×") + juce::String (v / 100, 2); });
        knob (de, "dHi", "AGUDOS", [] (double v) { return juce::String::fromUTF8 ("×") + juce::String (v / 100, 2); });
        knob (eq, "lc", "LOW CUT", [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v); }); knob (eq, "hc", "HIGH CUT", [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzS (v); });
        knob (eq, "tone", "TONE", [] (double v) { return std::abs (v) < 3 ? juce::String ("0") : (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)); }, true);
        knob (stp, "width", "WIDTH", pct0); knob (stp, "duck", "DUCK", [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
        knob (stp, "drel", "RELEASE", [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0, 2) + " s"; });
    }

private:
    // tiempo de decaimiento "medio" (lo que muestra DECAY), según la mezcla ROOM/PLATE/HALL
    double midRT (double k) const
    {
        const double rt[3] = { 0.4, 1.5, 3.0 }, w0[3] = { 0.5, 0.42, 0.62 }, wu[3] = { val ("rm") / 100.0, val ("pl") / 100.0, val ("hl") / 100.0 };
        double a = 0, b = 0, a0 = 0, b0 = 0; for (int s = 0; s < 3; ++s) { a += w0[s] * wu[s] * rt[s]; b += w0[s] * wu[s]; a0 += w0[s] * rt[s]; b0 += w0[s]; }
        return b <= 0 ? 0.0 : 3.0 * k * (a / b) / (a0 / b0);
    }
    double rtAt (double f) const   // forma del decaimiento por frecuencia (graves ×LOW, agudos amortiguados ×HIGH)
    {
        const double t0 = midRT (val ("dec")), lo = val ("dLo") / 100.0, hi = val ("dHi") / 100.0;
        auto shape = [&] (double fr) { const double b = 1 / (1 + std::pow (fr / 250.0, 2.0)); return (1 + (lo - 1) * b) / (1 + std::pow (fr / (4500.0 * hi), 1.5)); };
        return t0 * shape (f) / shape (1000);   // en 1 kHz vale exactamente DECAY
    }
    double eqAt (double f) const   // EQ de la reverb: TONE + LOW CUT + HIGH CUT (las mismas fórmulas del DSP)
    {
        const double fs = 48000, t = juce::jlimit (-1.f, 1.f, val ("tone") / 100.f), lc = val ("lc"), hc = val ("hc"); double db = 0;
        db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::LowShelf, 300, fs, 0.7071, t > 0 ? -2.5 * t : 2 * -t), f, fs);
        db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::HighShelf, 3500, fs, 0.7071, t > 0 ? 6 * t : 10 * t), f, fs);
        if (t < 0) db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::LowPass, 18000 * std::pow (4500.0 / 18000, -t), fs, 0.5, 0), f, fs);
        if (lc > 20.5) db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::HighPass, lc, fs, 0.7071, 0), f, fs);
        if (hc < 19900) db += dn::biquadMagDb (dn::makeBiquad (dn::BqType::LowPass, hc, fs, 0.7071, 0), f, fs);
        return db;
    }
    float tMax() const { double m = 1; for (double f = 20; f < 20000; f *= 1.3) m = std::max (m, rtAt (f)); return (float) std::ceil (m * 1.25); }
    float ty (juce::Rectangle<float> r, double t) const { return r.getBottom() - 16 - (r.getHeight() - 26) * (float) (t / tMax()); }
    float ey (juce::Rectangle<float> r, double db) const { return juce::jlimit (r.getY(), r.getBottom() - 16, r.getY() + 10 + (r.getHeight() - 26) * (float) ((18 - db) / 36)); }
    juce::Point<float> node (int k, juce::Rectangle<float> r) const
    {
        switch (k)
        {
            case 0: return { lx (r, 1000), ty (r, rtAt (1000)) };      // DECAY
            case 1: return { lx (r, 80), ty (r, rtAt (80)) };          // graves
            case 2: return { lx (r, 9000), ty (r, rtAt (9000)) };      // agudos
            case 3: { const double f = std::max (22.0, (double) val ("lc")); return { lx (r, f), ey (r, eqAt (f * 1.0)) }; }
            default: { const double f = std::min (19000.0, (double) val ("hc")); return { lx (r, f), ey (r, eqAt (f)) }; }
        }
    }
    int hitNode (juce::Point<float> p) const { const auto r = graph().reduced (10, 8); for (int k = 4; k >= 0; --k) if (node (k, r).getDistanceFrom (p) < 12) return k; return -1; }
    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        freqGrid (g, r);
        const float tm = tMax(); g.setFont (font (10)); for (float t = 0; t <= tm + 0.01f; t += tm > 8 ? 2.f : 1.f) { const float y = ty (r, t); g.setColour (juce::Colours::white.withAlpha (0.04f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); g.setColour (ui::dim().withAlpha (0.6f)); g.drawText (juce::String (t, 0) + " s", juce::Rectangle<float> (r.getX() + 2, y - 13, 40, 12), juce::Justification::left); }
        // curva de decaimiento (relleno)
        juce::Path p, fill; for (int i = 0; i <= 200; ++i) { const double f = 20 * std::pow (1000.0, i / 200.0); const float x = lx (r, f), y = ty (r, rtAt (f)); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
        fill = p; fill.lineTo (r.getRight(), r.getBottom() - 16); fill.lineTo (r.getX(), r.getBottom() - 16); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.35f), 0, r.getY(), col.withAlpha (0.02f), 0, r.getBottom(), false)); g.fillPath (fill);
        glowStroke (g, p, col, 2.4f, 16);
        // EQ de la reverb (línea blanca discontinua, escala ±18 dB a la derecha)
        juce::Path e; for (int i = 0; i <= 200; ++i) { const double f = 20 * std::pow (1000.0, i / 200.0); const float x = lx (r, f), y = ey (r, eqAt (f)); i ? e.lineTo (x, y) : e.startNewSubPath (x, y); }
        juce::Path d; const float dash[2] = { 6, 4 }; juce::PathStrokeType (1.4f).createDashedStroke (d, e, dash, 2); g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillPath (d);
        g.setColour (ui::dim().withAlpha (0.6f)); for (int db : { -12, 0, 12 }) g.drawText ((db > 0 ? "+" : "") + juce::String (db) + " dB", juce::Rectangle<float> (r.getRight() - 46, ey (r, db) - 13, 44, 12), juce::Justification::right);
        // puntos
        const char* nm[5] = { "DECAY", "GRAVES", "AGUDOS", "LOW CUT", "HIGH CUT" };
        for (int k = 0; k < 5; ++k)
        {
            const auto pt = node (k, r); const bool h = hover == k || drag == k, eqN = k >= 3;
            g.setColour (eqN ? juce::Colours::white : col.brighter (0.3f)); g.fillEllipse (pt.x - (h ? 7.f : 5.5f), pt.y - (h ? 7.f : 5.5f), h ? 14.f : 11.f, h ? 14.f : 11.f);
            g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (pt.x - 5.5f, pt.y - 5.5f, 11, 11, 1.2f);
            if (h || k == 0)
            {
                juce::String v = k == 0 ? juce::String (rtAt (1000), 2) + " s" : k == 1 ? juce::String::fromUTF8 ("×") + juce::String (val ("dLo") / 100, 2) : k == 2 ? juce::String::fromUTF8 ("×") + juce::String (val ("dHi") / 100, 2)
                                : k == 3 ? (val ("lc") <= 20.5f ? juce::String ("OFF") : hzS (val ("lc")) + " Hz") : (val ("hc") >= 19900 ? juce::String ("OFF") : hzS (val ("hc")) + " Hz");
                g.setColour (ui::text()); g.setFont (font (11, true)); g.drawText (juce::String (nm[k]) + "  " + v, juce::Rectangle<float> (pt.x - 80, pt.y - 26, 160, 14), juce::Justification::centred);
            }
        }
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String::fromUTF8 ("TIEMPO DE DECAIMIENTO POR FRECUENCIA  ·  - - -  EQ DE LA REVERB"), r.withHeight (14), juce::Justification::centredRight);
    }
    void graphDown (const juce::MouseEvent& e) override { drag = hitNode (e.position); if (drag >= 0) { begin (id (drag)); d0 = val (id (drag)); y0 = e.position.y; x0 = e.position.x; } }
    void graphDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return; const auto r = graph().reduced (10, 8); const float fine = e.mods.isAltDown() ? 0.25f : 1.f;
        if (drag == 0) setVal ("dec", juce::jlimit (0.25f, 2.5f, d0 * std::pow (2.f, -(e.position.y - y0) * fine / 90.f)));
        else if (drag <= 2) setVal (id (drag), juce::jlimit (25.f, 400.f, d0 * std::pow (2.f, -(e.position.y - y0) * fine / 70.f)));
        else { const double f = xf (r, x0 + (e.position.x - x0) * fine); if (drag == 3) setVal ("lc", (float) juce::jlimit (20.0, 1000.0, f)); else setVal ("hc", (float) juce::jlimit (1000.0, 20000.0, f)); }
        repaint();
    }
    void graphUp (const juce::MouseEvent&) override { if (drag >= 0) end (id (drag)); drag = -1; repaint(); }
    void graphDouble (const juce::MouseEvent& e) override { const int k = hitNode (e.position); if (k < 0) return; auto* q = proc.param (T, inst, id (k)); q->beginChangeGesture(); q->setValueNotifyingHost (q->getDefaultValue()); q->endChangeGesture(); repaint(); }
    void graphMove (const juce::MouseEvent& e) override { const int h = graph().contains (e.position) ? hitNode (e.position) : -1; if (h != hover) { hover = h; repaint(); } setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
    static const char* id (int k) { static const char* I[5] = { "dec", "dLo", "dHi", "lc", "hc" }; return I[k]; }
    int drag = -1, hover = -1; float d0 = 0, y0 = 0, x0 = 0;
};

// ================================================================ ECHOLOGY (estilo H-Delay)
class EchoAdv : public AdvWin
{
public:
    EchoAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Echo, i, juce::String::fromUTF8 ("ECHOLOGY  ·  DELAY AVANZADO"), std::move (c))
    {
        hint = juce::String::fromUTF8 ("Arrastra el primer eco de cada motor para elegir un tiempo libre · doble clic: volver al tiempo de la lista");
        const char* nm[3] = { "SLAPBACK", "STEREO (PING-PONG)", "LONG" };
        for (int e = 0; e < 3; ++e)
        {
            const int s = section (nm[e], 5); const juce::String n (e + 1);
            knob (s, ("a" + n).toRawUTF8(), "AMOUNT", pct0); combo (s, ("t" + n).toRawUTF8(), "TIEMPO", echoTimes (e));
            knob (s, ("tm" + n).toRawUTF8(), "TIEMPO LIBRE", [] (double v) { return v < 20 ? juce::String ("LISTA") : msS (v); });
            knob (s, ("fb" + n).toRawUTF8(), "FEEDBACK", [] (double v) { return v < 0 ? juce::String ("AUTO") : pct0 (v); });
            knob (s, ("an" + n).toRawUTF8(), "ANALOG", [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
            knob (s, ("md" + n).toRawUTF8(), "MOD DEPTH", [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
            knob (s, ("mr" + n).toRawUTF8(), "MOD RATE", [] (double v) { return juce::String (v, v < 1 ? 2 : 1) + " Hz"; });
            knob (s, ("lf" + n).toRawUTF8(), "LO-FI", [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
            knob (s, ("hp" + n).toRawUTF8(), "HPF", [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v); });
            knob (s, ("lp" + n).toRawUTF8(), "LPF", [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzS (v); });
        }
        const int g = section ("GLOBAL", 2); toggle (g, "sync", "SYNC");
        knob (g, "lc", "LOW CUT", [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v); }); knob (g, "hc", "HIGH CUT", [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzS (v); });
    }

private:
    static juce::Colour engCol (int e) { return e == 0 ? juce::Colour (0xffffc46b) : e == 1 ? juce::Colour (0xffff8a1f) : juce::Colour (0xffff4f6d); }
    double bpm() const { return val ("sync") > 0.5f ? proc.hostBpm.load() : (double) val ("bpm"); }
    double tSec (int e) const { return proc.echoSeconds (inst, e, bpm()); }
    double fbOf (int e) const { const float f = val (("fb" + juce::String (e + 1)).toRawUTF8()); if (f >= 0) return f / 100.0; const double a = val (("a" + juce::String (e + 1)).toRawUTF8()) / 100.0; return dn::Echology::kE[(size_t) e].fb * std::pow (a, 0.8); }
    double mixOf (int e) const { const double a = val (("a" + juce::String (e + 1)).toRawUTF8()) / 100.0; return dn::Echology::kE[(size_t) e].mix * std::pow (a, 1.25); }
    double window() const { double m = 1.2; for (int e = 0; e < 3; ++e) if (mixOf (e) > 0.002) m = std::max (m, tSec (e) * (fbOf (e) > 0.3 ? 6 : 3)); return std::min (6.0, m * 1.05); }
    float tx (juce::Rectangle<float> r, double t) const { return r.getX() + 40 + (r.getWidth() - 50) * (float) (t / window()); }
    static float hOf (double a) { return a <= 0 ? 0.f : juce::jlimit (0.f, 1.f, (float) ((20 * std::log10 (a) + 48) / 48)); }   // altura en escala de dB (−48…0)
    juce::Point<float> firstTap (int e, juce::Rectangle<float> r) const { const float cy = r.getCentreY(); return { tx (r, tSec (e)), cy - hOf (std::min (1.0, mixOf (e) * 1.6)) * (r.getHeight() / 2 - 22) }; }
    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const float cy = r.getCentreY(), hh = r.getHeight() / 2 - 22; const double W = window();
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine ((int) cy, r.getX() + 40, r.getRight());
        g.setFont (font (10)); g.setColour (ui::dim()); g.drawText ("L", juce::Rectangle<float> (r.getX(), cy - hh, 30, 14), juce::Justification::centred); g.drawText ("R", juce::Rectangle<float> (r.getX(), cy + hh - 14, 30, 14), juce::Justification::centred);
        const double step = W > 3 ? 0.5 : W > 1.5 ? 0.25 : 0.1;
        for (double t = 0; t <= W + 1e-6; t += step) { const float x = tx (r, t); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom() - 14); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText (juce::String (t, step < 0.25 ? 1 : 2) + " s", juce::Rectangle<float> (x - 24, r.getBottom() - 14, 48, 14), juce::Justification::centred); }
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (tx (r, 0) - 1.5f, cy - hh, 3, hh * 2, 1.5f);   // directo
        for (int e = 0; e < 3; ++e)
        {
            const double m = mixOf (e); if (m < 0.002) continue; const double t = tSec (e), fb = fbOf (e); const auto c = engCol (e);
            for (int n = 1; n < 60; ++n)
            {
                const double tt = t * n; if (tt > W) break; const double a = std::min (1.0, m * 1.6 * std::pow (fb, n - 1)); if (n > 1 && a < 0.004) break; if (e == 0 && n > 1 && fb <= 0) break;
                const float x = tx (r, tt), hgt = hOf (a) * hh; const bool left = e != 1 || (n % 2 == 1), right = e != 1 || (n % 2 == 0);
                g.setColour (c.withAlpha (n == 1 ? 1.f : 0.75f));
                if (left) g.fillRoundedRectangle (x - 2.5f + (float) e * 2, cy - hgt, 5, hgt, 2.5f);
                if (right) g.fillRoundedRectangle (x - 2.5f + (float) e * 2, cy, 5, hgt, 2.5f);
            }
            const auto ft = firstTap (e, r); const bool h = hover == e || drag == e;
            g.setColour (c); g.fillEllipse (ft.x - (h ? 7.f : 5.f), ft.y - (h ? 7.f : 5.f), h ? 14.f : 10.f, h ? 14.f : 10.f);
            const float fr = val (("tm" + juce::String (e + 1)).toRawUTF8()); const auto lab = echoTimes (e)[juce::roundToInt (val (("t" + juce::String (e + 1)).toRawUTF8()))];
            g.setFont (font (11, true)); g.setColour (c.brighter (0.2f));
            const char* nm[3] = { "SLAP", "STEREO", "LONG" };
            g.drawText (juce::String (nm[e]) + "  " + (fr >= 20 ? msS (fr) : lab + (lab.endsWith ("s") ? juce::String() : "  (" + msS (t * 1000) + ")")), juce::Rectangle<float> (ft.x + 9, ft.y - 8 - (float) e * 16, 220, 14), juce::Justification::centredLeft);
        }
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String ("BPM ") + juce::String (bpm(), 1) + (val ("sync") > 0.5f ? "  (DAW)" : ""), r.withHeight (14), juce::Justification::centredRight);
    }
    int hitTap (juce::Point<float> p) const { const auto r = graph().reduced (10, 8); for (int e = 2; e >= 0; --e) if (mixOf (e) >= 0.002 && firstTap (e, r).getDistanceFrom (p) < 12) return e; return -1; }
    void graphDown (const juce::MouseEvent& e) override { drag = hitTap (e.position); if (drag >= 0) begin (tmId (drag)); }
    void graphDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return; const auto r = graph().reduced (10, 8); const double t = (e.position.x - r.getX() - 40) / (r.getWidth() - 50) * window();
        setVal (tmId (drag), (float) juce::jlimit (20.0, 2000.0, std::round (t * 1000))); repaint();
    }
    void graphUp (const juce::MouseEvent&) override { if (drag >= 0) end (tmId (drag)); drag = -1; repaint(); }
    void graphDouble (const juce::MouseEvent& e) override { const int k = hitTap (e.position); if (k < 0) return; begin (tmId (k)); setVal (tmId (k), 0); end (tmId (k)); repaint(); }
    void graphMove (const juce::MouseEvent& e) override { const int h = graph().contains (e.position) ? hitTap (e.position) : -1; if (h != hover) { hover = h; repaint(); } setMouseCursor (h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor); }
    void tickAdv() override { const double b = bpm(); if (std::abs (b - shownBpm) > 0.05) { shownBpm = b; repaint(); } }
    static const char* tmId (int e) { static const char* I[3] = { "tm1", "tm2", "tm3" }; return I[e]; }
    int drag = -1, hover = -1; double shownBpm = 0;
};

// ================================================================ DUAL COMP (FET + OPTO)
class DualAdv : public AdvWin
{
public:
    DualAdv (DonatelloRackProcessor& p, int i, std::function<void()> c) : AdvWin (p, Type::Dual, i, juce::String::fromUTF8 ("DUAL COMP  ·  FET + OPTO AVANZADO"), std::move (c))
    {
        hint = juce::String::fromUTF8 ("FET (1176) primero, luego OPTO (LA-2A) · el umbral se adapta solo a tu voz: INPUT y PEAK REDUCTION lo mueven");
        const int f = section (juce::String::fromUTF8 ("FET  ·  1176"), 6, Black), o = section (juce::String::fromUTF8 ("OPTO  ·  LA-2A"), 5, Silver), g = section ("GENERAL", 3, Black);
        toggle (f, "fOn", "FET ON"); knob (f, "fIn", "INPUT", [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true);
        combo (f, "fRat", "RATIO", echoTimes (8));
        knob (f, "fAtk", "ATTACK", [] (double v) { return v < 1 ? juce::String (juce::roundToInt (v * 1000)) + juce::String::fromUTF8 (" µs") : juce::String (v, 1) + " ms"; });
        knob (f, "fRel", "RELEASE", [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000, 2) + " s"; });
        toggle (o, "oOn", "OPTO ON"); knob (o, "oPk", "PEAK RED.", [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, true);
        toggle (o, "oLim", "LIMIT"); knob (o, "oEmp", "EMPHASIS", [] (double v) { return v < 0.5 ? juce::String ("OFF") : pct0 (v); });
        knob (g, "amt", "MIX", pct0); knob (g, "scHp", "SC HPF", [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzS (v); }); toggle (g, "mkOn", "MAKEUP");
        hist.assign (180, { 0.f, 0.f });
    }

private:
    void tickAdv() override
    {
        const float a = proc.grFet[inst].load(), b = proc.grOpto[inst].load(); fv = a > fv ? a : std::max (a, fv - 0.6f); ov = b > ov ? b : std::max (b, ov - 0.3f);
        hist.erase (hist.begin()); hist.push_back ({ fv, ov }); repaint (graph().expanded (8).toNearestInt()); repaint (strip());
    }
    void paintGraph (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto plot = r.withTrimmedRight (230); float peak = 0; for (auto& h : hist) peak = std::max ({ peak, h.first, h.second }); const float mx = juce::jlimit (6.f, 24.f, std::ceil ((peak + 2) / 3) * 3);
        auto yOf = [&] (float db) { return plot.getY() + 6 + (plot.getHeight() - 22) * juce::jlimit (0.f, 1.f, db / mx); };
        g.setFont (font (10)); for (float d = 0; d <= mx + 0.01f; d += mx > 12 ? 6.f : 3.f) { const float y = yOf (d); g.setColour (juce::Colours::white.withAlpha (0.05f)); g.drawHorizontalLine ((int) y, plot.getX() + 34, plot.getRight()); g.setColour (ui::dim().withAlpha (0.7f)); g.drawText ("-" + juce::String (d, 0), juce::Rectangle<float> (plot.getX(), y - 7, 30, 14), juce::Justification::right); }
        const juce::Colour cf = col, co = juce::Colour (0xff60a5fa);
        for (int k = 0; k < 2; ++k)
        {
            juce::Path p; const float x0 = plot.getX() + 34, w = plot.getWidth() - 34;
            for (size_t i = 0; i < hist.size(); ++i) { const float x = x0 + w * (float) i / (float) (hist.size() - 1), y = yOf (k ? hist[i].second : hist[i].first); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
            juce::Path f = p; f.lineTo (x0 + w, yOf (0)); f.lineTo (x0, yOf (0)); f.closeSubPath(); const auto c = k ? co : cf;
            g.setColour (c.withAlpha (0.18f)); g.fillPath (f); glowStroke (g, p, c, 2.f, 10);
        }
        // lecturas grandes
        const auto side = r.withTrimmedLeft (r.getWidth() - 220);
        auto big = [&] (int k, float y) { const float v = k ? ov : fv; g.setColour (k ? co : cf); g.setFont (font (12, true)); g.drawText (k ? "OPTO" : "FET", juce::Rectangle<float> (side.getX(), y, side.getWidth(), 16), juce::Justification::left);
            g.setColour (ui::text()); g.setFont (font (34, true)); g.drawText ("-" + juce::String (v, 1), juce::Rectangle<float> (side.getX(), y + 16, side.getWidth() - 40, 40), juce::Justification::left);
            g.setColour (ui::dim()); g.setFont (font (12)); g.drawText ("dB", juce::Rectangle<float> (side.getX() + 100, y + 32, 40, 20), juce::Justification::left); };
        big (0, side.getY() + 6); big (1, side.getY() + 76);
        g.setColour (ui::dim()); g.setFont (font (10.5f));
        g.drawText (juce::String::fromUTF8 ("RATIO FET ") + echoTimes (8)[juce::roundToInt (val ("fRat"))] + (val ("oLim") > 0.5f ? juce::String::fromUTF8 ("  ·  OPTO LIMIT") : juce::String::fromUTF8 ("  ·  OPTO COMP")), juce::Rectangle<float> (side.getX(), side.getY() + 150, side.getWidth(), 14), juce::Justification::left);
        g.drawText (juce::String::fromUTF8 ("REDUCCIÓN DE GANANCIA · últimos 6 s"), plot.withTrimmedTop (plot.getHeight() - 14).withTrimmedLeft (40), juce::Justification::left);
    }
    // VU de aguja en la última celda del frente FET (negro) y del OPTO (plateado): muestra la reducción de cada etapa
    void faceplateExtras (juce::Graphics& g, int si, juce::Rectangle<float>, juce::Rectangle<float> cell) override
    {
        if (si > 1) return; const float gr = si ? ov : fv; const auto r = cell.reduced (6, 10).withTrimmedTop (4);
        g.setColour (juce::Colour (0xff1a1a1c)); g.fillRoundedRectangle (r, 4);
        const auto face = r.reduced (3); g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6e7b8), 0, face.getY(), juce::Colour (0xffd9c48a), 0, face.getBottom(), false)); g.fillRoundedRectangle (face, 2);
        const juce::Point<float> pv (face.getCentreX(), face.getBottom() + face.getHeight() * 0.35f); const float L = face.getHeight() * 1.05f, a0 = -0.85f, a1 = 0.85f;
        g.setColour (juce::Colour (0xff2b2418)); for (int k = 0; k <= 6; ++k) { const float a = a1 - (a1 - a0) * (float) k / 6; g.drawLine (pv.x + L * 0.82f * std::sin (a), pv.y - L * 0.82f * std::cos (a), pv.x + L * 0.92f * std::sin (a), pv.y - L * 0.92f * std::cos (a), 1.f); }
        g.setFont (font (7.5f, true)); g.drawText ("GR", face.withTrimmedTop (face.getHeight() * 0.55f), juce::Justification::centred);
        { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (face.toNearestInt()); const float a = a1 - (a1 - a0) * juce::jlimit (0.f, 1.f, gr / 20.f);
          g.setColour (juce::Colour (0xffb3261e)); g.drawLine (pv.x, pv.y, pv.x + L * std::sin (a), pv.y - L * std::cos (a), 1.4f); }
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), 0, face.getY(), juce::Colours::transparentWhite, 0, face.getCentreY(), false)); g.fillRoundedRectangle (face, 2);
    }
    std::vector<std::pair<float, float>> hist; float fv = 0, ov = 0;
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
