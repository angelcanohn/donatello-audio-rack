// SWEET TRICK · EQ paramétrico a pantalla completa (se abre con clic en la gráfica de la tarjeta)
//  · Analizador de espectro en tiempo real (entrada tenue, salida rellena) con inclinación de 4,5 dB/oct, como los EQ modernos.
//  · Curva total idéntica al DSP (truco Pultec + LOW CUT / HIGH CUT + 6 bandas) y la curva de cada banda en su color.
//  · Un clic en un hueco: crea una banda ahí · arrastrar un punto: frecuencia/ganancia · rueda: Q
//    doble clic en un punto: quita la banda · clic derecho: tipo / pendiente / quitar · Alt/Opción + arrastrar: ajuste fino.
//  Todo son parámetros del plugin (automatizables desde el DAW); cada gesto se envía con begin/endChangeGesture.
#pragma once
#include "Cards.h"
#include <juce_dsp/juce_dsp.h>

namespace ui {

class SweetEQ : public juce::Component, private juce::Timer
{
public:
    SweetEQ (DonatelloRackProcessor& p, int instance, std::function<void()> close) : proc (p), inst (instance), onClose (std::move (close))
    {
        setWantsKeyboardFocus (true);
        closeB.setButtonText ("X"); closeB.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (closeB);
        for (auto* k : { &fK, &gK, &qK, &lcK, &hcK, &mixK, &rngK, &thrK, &atkK, &relK }) addAndMakeVisible (k);
        addAndMakeVisible (dynOn); addAndMakeVisible (autoB);
        autoB.setButtonText ("AUTO"); autoB.setClickingTogglesState (true); autoB.setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.3f)); autoB.setColour (juce::TextButton::textColourOnId, col);
        autoB.setTooltip (juce::String::fromUTF8 ("Umbral automático: cada banda aprende el balance habitual de su zona frente a la voz y actúa solo cuando sobresale (no depende del volumen)"));
        autoA = std::make_unique<BA> (proc.apvts, rack::pid (T, inst, "dAuto"), autoB);
        atkA = std::make_unique<SA> (proc.apvts, rack::pid (T, inst, "dAtk"), atkK); relA = std::make_unique<SA> (proc.apvts, rack::pid (T, inst, "dRel"), relK);
        setupKnob (atkK, col, [] (double v) { return juce::String (v, v < 10 ? 1 : 0); }, true); setupKnob (relK, col, [] (double v) { return juce::String (juce::roundToInt (v)); }, true);
        for (auto* c : { &typeC, &lcSlC, &hcSlC }) addAndMakeVisible (c);
        typeC.addItemList ({ "Bell", "Low Shelf", "High Shelf", "Notch" }, 1); lcSlC.addItemList (rack::echoTimes (5), 1); hcSlC.addItemList (rack::echoTimes (5), 1);
        addAndMakeVisible (bandOn); addAndMakeVisible (lcOn); addAndMakeVisible (hcOn);
        lcA = std::make_unique<SA> (proc.apvts, rack::pid (T, inst, "lc"), lcK); hcA = std::make_unique<SA> (proc.apvts, rack::pid (T, inst, "hc"), hcK);
        mixA = std::make_unique<SA> (proc.apvts, rack::pid (T, inst, "amt"), mixK);
        setupKnob (lcK, col, shortHz, true); setupKnob (hcK, col, shortHz, true); setupKnob (mixK, col, pctFmt, true);
        lcOnA = std::make_unique<BA> (proc.apvts, rack::pid (T, inst, "lcOn"), lcOn); hcOnA = std::make_unique<BA> (proc.apvts, rack::pid (T, inst, "hcOn"), hcOn);
        lcSlA = std::make_unique<CA> (proc.apvts, rack::pid (T, inst, "lcSl"), lcSlC); hcSlA = std::make_unique<CA> (proc.apvts, rack::pid (T, inst, "hcSl"), hcSlC);
        int first = 0; for (int k = 0; k < 6; ++k) if (val (bid (k, "on")) > 0.5f) { first = k; break; }
        select (first);
        proc.sweetWatch = inst; spec.fill (-120.f); specPre.fill (-120.f);
        startTimerHz (30);
    }
    ~SweetEQ() override { if (proc.sweetWatch.load() == inst) proc.sweetWatch = -1; }

    void resized() override
    {
        const auto pn = panel(); closeB.setBounds (pn.getRight() - 44, pn.getY() + 14, 28, 28);
        auto st = strip();
        const int kw = 64, top = st.getY() + 22;
        bandOn.setBounds (st.getX() + 10, top + 8, 26, 26); typeC.setBounds (st.getX() + 42, top + 10, 112, 24);
        fK.setBounds (st.getX() + 164, top - 6, kw, kw); gK.setBounds (st.getX() + 234, top - 6, kw, kw); qK.setBounds (st.getX() + 304, top - 6, kw, kw);
        const int cx = st.getX() + 420;
        lcOn.setBounds (cx, top + 8, 24, 24); lcK.setBounds (cx + 28, top - 6, kw, kw); lcSlC.setBounds (cx + 96, top + 10, 98, 24);
        hcOn.setBounds (cx + 220, top + 8, 24, 24); hcK.setBounds (cx + 248, top - 6, kw, kw); hcSlC.setBounds (cx + 316, top + 10, 98, 24);
        const int dx = cx + 444;   // DINÁMICO
        dynOn.setBounds (dx, top + 8, 24, 24); rngK.setBounds (dx + 30, top - 6, kw, kw); thrK.setBounds (dx + 100, top - 6, kw, kw); autoB.setBounds (dx + 172, top + 10, 56, 24);
        atkK.setBounds (dx + 236, top - 6, kw, kw); relK.setBounds (dx + 306, top - 6, kw, kw);
        mixK.setBounds (st.getRight() - 84, top - 6, kw, kw);
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        const auto pn = panel().toFloat(); g.setColour (juce::Colour (0xff131417)); g.fillRoundedRectangle (pn, 14); g.setColour (col.withAlpha (0.35f)); g.drawRoundedRectangle (pn, 14, 1.2f);
        g.setColour (ui::text()); g.setFont (font (20, true)); g.drawText ("SWEET TRICK  " + juce::String::fromUTF8 ("·") + "  EQ", pn.withHeight (56).reduced (24, 0), juce::Justification::centredLeft);
        if (pn.getWidth() > 1180) g.setColour (ui::dim()); else g.setColour (juce::Colours::transparentBlack); g.setFont (font (11)); g.drawText (juce::String::fromUTF8 ("Clic: crear banda · Arrastrar: frecuencia/ganancia · Rueda: Q · Clic derecho: tipo / dinámico · Esc para cerrar"), pn.withHeight (56).reduced (24, 0).withTrimmedRight (60), juce::Justification::centredRight);
        paintGraph (g);
        // franja inferior
        const auto st = strip().toFloat(); g.setColour (juce::Colour (0xff0d0e11)); g.fillRoundedRectangle (st, 10);
        g.setFont (font (11, true));
        auto hdr = [&] (const juce::String& s, float x, float w, juce::Colour c) { g.setColour (c); g.drawText (s, juce::Rectangle<float> (x, st.getY() + 6, w, 14), juce::Justification::centredLeft); };
        hdr ("BANDA " + juce::String (sel + 1), st.getX() + 12, 140, bandCol (sel));
        g.setColour (ui::dim()); g.setFont (font (10)); for (auto [k, t] : { std::pair<juce::Slider*, const char*> { &fK, "FREQ" }, { &gK, "GAIN" }, { &qK, "Q" }, { &lcK, "LOW CUT" }, { &hcK, "HIGH CUT" }, { &mixK, "PULTEC MIX" }, { &rngK, "RANGE" }, { &thrK, "THRESHOLD" }, { &atkK, "ATTACK ms" }, { &relK, "RELEASE ms" } })
            g.drawText (t, k->getBounds().toFloat().withY ((float) k->getBottom()).withHeight (14).expanded (20, 0), juce::Justification::centred);
        hdr (juce::String::fromUTF8 ("DINÁMICO · BANDA ") + juce::String (sel + 1), (float) dynOn.getX(), 200, val (bid (sel, "d")) > 0.5f ? bandCol (sel) : ui::dim());
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawVerticalLine (dynOn.getX() - 14, st.getY() + 10, st.getBottom() - 10);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawVerticalLine (strip().getX() + 404, st.getY() + 10, st.getBottom() - 10); g.drawVerticalLine (strip().getRight() - 104, st.getY() + 10, st.getBottom() - 10);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! panel().contains (e.getPosition())) { if (onClose) onClose(); return; }
        int h = hit (e.position); drag = h; dragged = false; fine0 = e.position;
        if (h >= 0 && h < 6) select (h);
        if (e.mods.isPopupMenu()) { if (h >= 0) menu (h); drag = -1; return; }
        if (h < 0 && graph().contains (e.position))                                 // un clic en un hueco: crea una banda ahí y ya se puede arrastrar
        {
            int k = -1; for (int b = 0; b < 6; ++b) if (val (bid (b, "on")) < 0.5f) { k = b; break; }
            if (k >= 0)
            {
                const float f = x2f (e.position.x), gd = juce::jlimit (-24.f, 24.f, y2db (e.position.y));
                setNow (bid (k, "t"), f < 45 ? 1.f : f > 14000 ? 2.f : 0.f); setNow (bid (k, "f"), f); setNow (bid (k, "g"), gd); setNow (bid (k, "q"), f < 45 || f > 14000 ? 0.71f : 1.f); setNow (bid (k, "on"), 1);
                select (k); h = drag = k; createdAt = juce::Time::getMillisecondCounter(); repaint();
            }
        }
        if (h >= 0 && h < 6) { gesture (bid (h, "f"), true); if (val (bid (h, "t")) < 2.5f) gesture (bid (h, "g"), true); }
        if (h == 6) gesture (rack::pid (T, inst, "lc"), true); if (h == 7) gesture (rack::pid (T, inst, "hc"), true);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return; dragged = true;
        juce::Point<float> pos = e.position; if (e.mods.isAltDown()) pos = fine0 + (e.position - fine0) * 0.2f;   // ajuste fino
        const float f = x2f (pos.x);
        if (drag < 6) { set (bid (drag, "f"), f); if (val (bid (drag, "t")) < 2.5f) set (bid (drag, "g"), juce::jlimit (-24.f, 24.f, y2db (pos.y))); }
        else set (rack::pid (T, inst, drag == 6 ? "lc" : "hc"), f);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (drag >= 0 && drag < 6) { gesture (bid (drag, "f"), false); if (val (bid (drag, "t")) < 2.5f) gesture (bid (drag, "g"), false); }
        if (drag == 6) gesture (rack::pid (T, inst, "lc"), false); if (drag == 7) gesture (rack::pid (T, inst, "hc"), false);
        drag = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! graph().contains (e.position)) return;
        const int h = hit (e.position);
        if (juce::Time::getMillisecondCounter() - createdAt < 600) return;                             // el doble clic que acaba de crear la banda no la borra
        if (h >= 0 && h < 6) { setNow (bid (h, "on"), 0); repaint(); return; }                      // quitar banda
        if (h == 6 || h == 7) { const auto id = rack::pid (T, inst, h == 6 ? "lcOn" : "hcOn"); setNow (id, val (id) > 0.5f ? 0.f : 1.f); return; }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int h = hit (e.position); if (h < 0 || h >= 6) h = graph().contains (e.position) ? sel : -1; if (h < 0) return;
        const auto id = bid (h, "q"); const float q = val (id) * std::pow (1.15f, (w.deltaY > 0 ? 1.f : -1.f) * (w.isReversed ? -1.f : 1.f));
        setNow (id, juce::jlimit (0.1f, 18.f, q)); repaint();
    }
    void mouseMove (const juce::MouseEvent& e) override { const int h = hit (e.position); if (h != hover) { hover = h; repaint(); } setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::CrosshairCursor); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { setNow (bid (sel, "on"), 0); repaint(); return true; }
        return false;
    }

private:
    static constexpr rack::Type T = rack::Type::Sweet;
    static juce::String shortHz (double v) { return v >= 1000 ? juce::String (v / 1000, v >= 10000 ? 1 : 2) + "k" : juce::String (juce::roundToInt (v)); }
    juce::Rectangle<int> panel() const { return getLocalBounds().reduced (juce::jmax (20, (getWidth() - 1500) / 2), 26); }
    juce::Rectangle<int> strip() const { const auto p = panel(); return { p.getX() + 20, p.getBottom() - 112, p.getWidth() - 40, 96 }; }
    juce::Rectangle<float> graph() const { const auto p = panel(); return juce::Rectangle<int> (p.getX() + 20, p.getY() + 58, p.getWidth() - 40, p.getHeight() - 58 - 126).toFloat(); }
    static constexpr float kRange = 18.f;
    float f2x (float f) const { const auto r = graph(); return r.getX() + r.getWidth() * std::log (f / 20.f) / std::log (1000.f); }
    float x2f (float x) const { const auto r = graph(); return juce::jlimit (20.f, 20000.f, 20.f * std::pow (1000.f, (x - r.getX()) / r.getWidth())); }
    float db2y (float d) const { const auto r = graph(); return r.getCentreY() - d / kRange * r.getHeight() * 0.5f; }
    float y2db (float y) const { const auto r = graph(); return (r.getCentreY() - y) / (r.getHeight() * 0.5f) * kRange; }
    float s2y (float d) const { const auto r = graph(); return r.getBottom() - (d + 90.f) / 90.f * r.getHeight(); }   // analizador: −90…0 dBFS
    static juce::Colour bandCol (int k) { static const juce::uint32 c[6] = { 0xffff6b6b, 0xffffb347, 0xfff5e663, 0xff6ee7a8, 0xff5ab8ff, 0xffc58cff }; return juce::Colour (c[k % 6]); }

    juce::String bid (int k, const char* s) const { return rack::pid (T, inst, (juce::String ("b") + juce::String (k + 1) + s).toRawUTF8()); }
    juce::RangedAudioParameter* prm (const juce::String& id) const { return proc.apvts.getParameter (id); }
    float val (const juce::String& id) const { auto* p = prm (id); return p ? p->convertFrom0to1 (p->getValue()) : 0.f; }
    void set (const juce::String& id, float v) { if (auto* p = prm (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void setNow (const juce::String& id, float v) { if (auto* p = prm (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); } }
    void gesture (const juce::String& id, bool begin) { if (auto* p = prm (id)) { if (begin) p->beginChangeGesture(); else p->endChangeGesture(); } }

    void select (int k)
    {
        sel = juce::jlimit (0, 5, k);
        fA.reset(); gA.reset(); qA.reset(); tA.reset(); onA.reset(); rA.reset(); thA.reset(); dA.reset();
        const auto c = bandCol (sel);
        fA = std::make_unique<SA> (proc.apvts, bid (sel, "f"), fK); gA = std::make_unique<SA> (proc.apvts, bid (sel, "g"), gK); qA = std::make_unique<SA> (proc.apvts, bid (sel, "q"), qK);
        setupKnob (fK, c, shortHz, true); setupKnob (gK, c, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1); }, true, true); setupKnob (qK, c, [] (double v) { return juce::String (v, 2); }, true);
        tA = std::make_unique<CA> (proc.apvts, bid (sel, "t"), typeC); onA = std::make_unique<BA> (proc.apvts, bid (sel, "on"), bandOn);
        rA.reset(); thA.reset(); dA.reset();
        rA = std::make_unique<SA> (proc.apvts, bid (sel, "r"), rngK); thA = std::make_unique<SA> (proc.apvts, bid (sel, "th"), thrK); dA = std::make_unique<BA> (proc.apvts, bid (sel, "d"), dynOn);
        setupKnob (rngK, c, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1); }, true, true); setupKnob (thrK, c, [] (double v) { return juce::String (v, 0); }, true);
        bandOn.col = c; dynOn.col = c; dynOn.onStateChange = [this] { repaint(); }; repaint();
    }
    // −1 nada · 0–5 bandas · 6 LOW CUT · 7 HIGH CUT
    int hit (juce::Point<float> p) const
    {
        int best = -1; float bd = 15.f * 15.f;
        for (int k = 0; k < 6; ++k) if (val (bid (k, "on")) > 0.5f) { const auto n = node (k); const float d = n.getDistanceSquaredFrom (p); if (d < bd) { bd = d; best = k; } }
        for (int c = 0; c < 2; ++c) { const auto n = cutNode (c); const float d = n.getDistanceSquaredFrom (p); if (d < bd) { bd = d; best = 6 + c; } }
        return best;
    }
    juce::Point<float> node (int k) const { const bool notch = val (bid (k, "t")) > 2.5f; return { f2x (val (bid (k, "f"))), notch ? db2y (0) : db2y (juce::jlimit (-kRange, kRange, val (bid (k, "g")))) }; }
    juce::Point<float> cutNode (int c) const { return { f2x (val (rack::pid (T, inst, c ? "hc" : "lc"))), db2y (0) }; }
    void menu (int h)
    {
        juce::PopupMenu m; juce::Component::SafePointer<SweetEQ> sp (this);
        if (h < 6)
        {
            const int t = juce::roundToInt (val (bid (h, "t"))); const char* nm[4] = { "Bell", "Low Shelf", "High Shelf", "Notch" };
            for (int i = 0; i < 4; ++i) m.addItem (1 + i, nm[i], true, i == t);
            m.addSeparator(); m.addItem (11, juce::String::fromUTF8 ("Dinámica"), true, val (bid (h, "d")) > 0.5f); m.addItem (10, "Quitar banda");
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [sp, h] (int r) { if (! sp) return; if (r >= 1 && r <= 4) sp->setNow (sp->bid (h, "t"), (float) (r - 1)); if (r == 10) sp->setNow (sp->bid (h, "on"), 0);
                if (r == 11) sp->setNow (sp->bid (h, "d"), sp->val (sp->bid (h, "d")) > 0.5f ? 0.f : 1.f); sp->repaint(); });
        }
        else
        {
            const bool hc = h == 7; const auto sl = rack::pid (T, inst, hc ? "hcSl" : "lcSl"), on = rack::pid (T, inst, hc ? "hcOn" : "lcOn"); const int cur = juce::roundToInt (val (sl));
            for (int i = 0; i < 3; ++i) m.addItem (1 + i, rack::echoTimes (5)[i], true, i == cur);
            m.addSeparator(); m.addItem (10, val (on) > 0.5f ? "Desactivar" : "Activar");
            m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [sp, sl, on] (int r) { if (! sp) return; if (r >= 1 && r <= 3) sp->setNow (sl, (float) (r - 1)); if (r == 10) sp->setNow (on, sp->val (on) > 0.5f ? 0.f : 1.f); sp->repaint(); });
        }
    }

    void timerCallback() override
    {
        proc.sweetWatch = inst; thrK.setEnabled (! autoB.getToggleState()); thrK.setAlpha (autoB.getToggleState() ? 0.35f : 1.f);
        pull (proc.sweetFifo[inst], ring, rp, spec); pull (proc.sweetPreFifo[inst], ringPre, rpPre, specPre);
        repaint (graph().expanded (6).toNearestInt());
    }
    static constexpr int kOrder = 12, kN = 1 << kOrder;
    void pull (DonatelloRackProcessor::SpecFifo& f, std::array<float, kN>& rg, int& pos, std::array<float, kN / 2>& out)
    {
        float tmp[8192]; const int got = f.pull (tmp, 8192); for (int i = 0; i < got; ++i) { rg[(size_t) pos] = tmp[i]; pos = (pos + 1) % kN; }
        std::array<float, kN * 2> d {}; for (int i = 0; i < kN; ++i) d[(size_t) i] = rg[(size_t) ((pos + i) % kN)];
        win.multiplyWithWindowingTable (d.data(), kN); fft.performFrequencyOnlyForwardTransform (d.data());
        const float fs = (float) juce::jmax (8000.0, proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0);
        for (int i = 1; i < kN / 2; ++i)
        {
            const float fr = (float) i * fs / (float) kN, tilt = 4.5f * std::log2 (juce::jmax (20.f, fr) / 1000.f);
            const float db = juce::Decibels::gainToDecibels (d[(size_t) i] / (float) (kN / 4), -120.f) + tilt;
            out[(size_t) i] = db > out[(size_t) i] ? out[(size_t) i] + (db - out[(size_t) i]) * 0.6f : juce::jmax (db, out[(size_t) i] - 1.2f);
        }
    }
    juce::Path specPath (const std::array<float, kN / 2>& s, bool closed) const
    {
        const auto r = graph(); const float fs = (float) (proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0); juce::Path p; bool started = false;
        for (float x = r.getX(); x <= r.getRight(); x += 2.f)
        {
            const float f = x2f (x), bin = f * (float) kN / fs; const int b0 = juce::jlimit (1, kN / 2 - 2, (int) bin);
            const float f1 = x2f (x + 2.f); const int b1 = juce::jlimit (b0, kN / 2 - 1, (int) (f1 * (float) kN / fs));
            float v = s[(size_t) b0] + (s[(size_t) b0 + 1] - s[(size_t) b0]) * (bin - (float) b0); for (int b = b0 + 1; b <= b1; ++b) v = juce::jmax (v, s[(size_t) b]);
            const float y = juce::jlimit (r.getY(), r.getBottom(), s2y (v));
            if (! started) { if (closed) { p.startNewSubPath (x, r.getBottom()); p.lineTo (x, y); } else p.startNewSubPath (x, y); started = true; } else p.lineTo (x, y);
        }
        if (closed) { p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath(); }
        return p;
    }
    void paintGraph (juce::Graphics& g)
    {
        const auto r = graph(); g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
        g.saveState(); g.reduceClipRegion (r.toNearestInt());
        g.setFont (font (10));
        for (float f : { 30.f, 50.f, 100.f, 200.f, 300.f, 500.f, 1000.f, 2000.f, 3000.f, 5000.f, 10000.f, 20000.f })
        { const float x = f2x (f); g.setColour (juce::Colours::white.withAlpha (f == 100.f || f == 1000.f || f == 10000.f ? 0.09f : 0.045f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
          g.setColour (ui::dim()); g.drawText (f >= 1000 ? juce::String (f / 1000, 0) + "k" : juce::String ((int) f), juce::Rectangle<float> (x + 3, r.getBottom() - 16, 40, 14), juce::Justification::centredLeft); }
        for (float d = -kRange; d <= kRange; d += 6) { const float y = db2y (d); g.setColour (juce::Colours::white.withAlpha (d == 0 ? 0.12f : 0.045f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
          g.setColour (ui::dim()); g.drawText ((d > 0 ? "+" : "") + juce::String ((int) d), juce::Rectangle<float> (r.getRight() - 34, y - 7, 30, 14), juce::Justification::centredRight); }
        // analizador
        g.setColour (juce::Colours::white.withAlpha (0.18f)); g.strokePath (specPath (specPre, false), juce::PathStrokeType (1.f));
        const auto sp = specPath (spec, true); g.setColour (col.withAlpha (0.13f)); g.fillPath (sp);
        // bandas
        const auto S = proc.sweetSettings (inst);
        for (int k = 0; k < 6; ++k)
        {
            const auto& b = S.b[(size_t) k]; if (! b.on) continue; juce::Path p, fl; const auto c = bandCol (k);
            for (float x = r.getX(); x <= r.getRight(); x += 3.f) { const float y = db2y ((float) dn::SweetTrick::bandDb (b, x2f (x))); if (x == r.getX()) { p.startNewSubPath (x, y); fl.startNewSubPath (x, db2y (0)); } p.lineTo (x, y); fl.lineTo (x, y); }
            fl.lineTo (r.getRight(), db2y (0)); fl.closeSubPath(); g.setColour (c.withAlpha (k == sel ? 0.16f : 0.07f)); g.fillPath (fl); g.setColour (c.withAlpha (0.45f)); g.strokePath (p, juce::PathStrokeType (1.f));
        }
        // zona dinámica de cada banda: entre su ganancia fija y fija + RANGE
        bool anyDyn = false; auto live = S;
        for (int k = 0; k < 6; ++k)
        {
            auto b = S.b[(size_t) k]; if (! b.on || ! b.dyn || b.type == 3) continue; anyDyn = true; const auto c = bandCol (k);
            live.b[(size_t) k].g += proc.sweetDyn[inst][k].load();
            juce::Path z; auto b2 = b; b2.g += b.range;
            for (float x = r.getX(); x <= r.getRight(); x += 3.f) { const float y = db2y ((float) dn::SweetTrick::bandDb (b, x2f (x))); x == r.getX() ? z.startNewSubPath (x, y) : z.lineTo (x, y); }
            for (float x = r.getRight(); x >= r.getX(); x -= 3.f) z.lineTo (x, db2y ((float) dn::SweetTrick::bandDb (b2, x2f (x))));
            z.closeSubPath(); g.setColour (c.withAlpha (0.13f)); g.fillPath (z);
            juce::Path e; for (float x = r.getX(); x <= r.getRight(); x += 3.f) { const float y = db2y ((float) dn::SweetTrick::bandDb (b2, x2f (x))); x == r.getX() ? e.startNewSubPath (x, y) : e.lineTo (x, y); }
            const float dl[2] = { 4, 4 }; juce::PathStrokeType (1.f).createDashedStroke (e, e, dl, 2); g.setColour (c.withAlpha (0.6f)); g.fillPath (e);
        }
        // curva total (idéntica al DSP); con bandas dinámicas: la fija tenue y la que suena ahora brillante
        juce::Path tot, now;
        for (float x = r.getX(); x <= r.getRight(); x += 2.f) { const float f = x2f (x), y = db2y ((float) dn::SweetTrick::totalDb (S, f)); x == r.getX() ? tot.startNewSubPath (x, y) : tot.lineTo (x, y);
            if (anyDyn) { const float y2 = db2y ((float) dn::SweetTrick::totalDb (live, f)); x == r.getX() ? now.startNewSubPath (x, y2) : now.lineTo (x, y2); } }
        if (anyDyn) { g.setColour (col.withAlpha (0.35f)); g.strokePath (tot, juce::PathStrokeType (1.2f)); glowStroke (g, now, col, 2.4f, 12); }
        else glowStroke (g, tot, col, 2.4f, 12);
        // puntos
        for (int c = 0; c < 2; ++c)
        {
            const bool on = c ? S.hcOn : S.lcOn; const auto n = cutNode (c); const auto rc = juce::Rectangle<float> (n.x - 7, n.y - 7, 14, 14);
            g.setColour (on ? juce::Colours::white : juce::Colours::white.withAlpha (0.3f)); if (on) g.fillRoundedRectangle (rc, 3); else g.drawRoundedRectangle (rc, 3, 1.4f);
            if (hover == 6 + c || drag == 6 + c) label (g, juce::String (c ? "HIGH CUT " : "LOW CUT ") + hzFmt (c ? S.hc : S.lc) + (on ? "" : " (off)"), n.translated (0, -22));
        }
        for (int k = 0; k < 6; ++k)
        {
            if (! S.b[(size_t) k].on) continue; const auto n = node (k); const auto c = bandCol (k); const float rr = k == sel ? 11.f : 9.f;
            g.setColour (c.withAlpha (0.25f)); g.fillEllipse (n.x - rr - 4, n.y - rr - 4, (rr + 4) * 2, (rr + 4) * 2);
            if (S.b[(size_t) k].dyn) { g.setColour (c); juce::Path ring; ring.addEllipse (n.x - rr - 6, n.y - rr - 6, (rr + 6) * 2, (rr + 6) * 2); const float dl[2] = { 3, 3 }; juce::PathStrokeType (1.4f).createDashedStroke (ring, ring, dl, 2); g.fillPath (ring); }
            g.setColour (c); g.fillEllipse (n.x - rr, n.y - rr, rr * 2, rr * 2); g.setColour (juce::Colours::black); g.setFont (font (11, true)); g.drawText (juce::String (k + 1), juce::Rectangle<float> (n.x - rr, n.y - rr, rr * 2, rr * 2), juce::Justification::centred);
            if (k == sel || hover == k || drag == k) { const auto& b = S.b[(size_t) k]; label (g, hzFmt (b.f) + (b.type == 3 ? juce::String() : "  " + juce::String (b.g, 1) + " dB") + "  Q " + juce::String (b.q, 2) + (b.dyn ? juce::String::fromUTF8 ("  · DYN ") + (b.type == 3 ? juce::String() : juce::String (b.range, 1) + " dB") : juce::String()), n.translated (0, n.y < r.getCentreY() ? 26.f : -26.f)); }
        }
        g.restoreState();
    }
    void label (juce::Graphics& g, const juce::String& s, juce::Point<float> c) const
    {
        g.setFont (font (11.5f)); const float w = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), s) + 14; const auto r = juce::Rectangle<float> (c.x - w / 2, c.y - 10, w, 20);
        g.setColour (juce::Colour (0xe0101114)); g.fillRoundedRectangle (r, 6); g.setColour (ui::text()); g.drawText (s, r, juce::Justification::centred);
    }

    DonatelloRackProcessor& proc; int inst; std::function<void()> onClose; juce::Colour col { 0xfff59e0b };
    juce::Slider rngK, thrK, atkK, relK; juce::TextButton autoB; PowerButton dynOn { juce::Colour (0xfff59e0b) }; std::unique_ptr<SA> rA, thA, atkA, relA; std::unique_ptr<BA> dA, autoA;
    juce::TextButton closeB; juce::Slider fK, gK, qK, lcK, hcK, mixK; juce::ComboBox typeC, lcSlC, hcSlC; PowerButton bandOn { juce::Colour (0xfff59e0b) }, lcOn { juce::Colours::white }, hcOn { juce::Colours::white };
    std::unique_ptr<SA> fA, gA, qA, lcA, hcA, mixA; std::unique_ptr<CA> tA, lcSlA, hcSlA; std::unique_ptr<BA> onA, lcOnA, hcOnA;
    int sel = 0, drag = -1, hover = -1; bool dragged = false; juce::uint32 createdAt = 0; juce::Point<float> fine0;
    juce::dsp::FFT fft { kOrder }; juce::dsp::WindowingFunction<float> win { (size_t) kN, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, kN> ring {}, ringPre {}; int rp = 0, rpPre = 0; std::array<float, kN / 2> spec {}, specPre {};
};

} // namespace ui
