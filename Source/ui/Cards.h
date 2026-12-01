// Tarjetas de cada módulo del rack
#pragma once
#include "Look.h"
#include "../PluginProcessor.h"
#include "../dsp/SweetTrick.h"

namespace ui {
using namespace rack;
using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

class PowerButton : public juce::ToggleButton
{
public:
    explicit PowerButton (juce::Colour c) : col (c) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics& g, bool hl, bool) override { drawPower (g, getLocalBounds().toFloat().reduced (2), col, getToggleState()); if (hl) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillEllipse (getLocalBounds().toFloat()); } }
    juce::Colour col;
};

class DotsButton : public juce::Button
{
public:
    DotsButton() : juce::Button ("menu") {}
    void paintButton (juce::Graphics& g, bool hl, bool) override
    { g.setColour (hl ? juce::Colours::white : ui::text().withAlpha (0.8f)); const auto c = getLocalBounds().toFloat().getCentre(); for (int i = -1; i <= 1; ++i) g.fillEllipse (c.x + (float) i * 7 - 2, c.y - 2, 4, 4); }
};

// knob con aro de color; formato de texto propio
inline void setupKnob (juce::Slider& s, juce::Colour c, std::function<juce::String (double)> fmt, bool showValue = true, bool bip = false)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    s.getProperties().set ("col", (juce::int64) c.getARGB()); s.getProperties().set ("showValue", showValue); s.getProperties().set ("bip", bip);
    s.textFromValueFunction = std::move (fmt); s.setVelocityBasedMode (false); s.setMouseDragSensitivity (220);
    s.setPopupDisplayEnabled (! showValue, true, nullptr);
}
inline juce::String pctFmt (double v) { return juce::String (juce::roundToInt (v)) + "%"; }
inline juce::String dbFmt (double v) { return juce::String (v, 1) + " dB"; }
inline juce::String hzFmt (double v) { return v >= 1000 ? juce::String (v / 1000, v >= 10000 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }

class ModuleCard : public juce::Component
{
public:
    std::function<void (int pos, const juce::String& action)> onAction;   // "dup", "del", "reset"
    std::function<void (ModuleCard&, const juce::MouseEvent&)> onDragStart;

    ModuleCard (DonatelloRackProcessor& p, Slot s, int pos) : proc (p), slot (s), position (pos), I (info (s.type)), col (juce::Colour (I.colour)), power (col)
    {
        if (auto* pp = proc.param (s.type, s.inst, I.type == Type::Input ? "lcOn" : "on"); pp && I.type != Type::Input) { addAndMakeVisible (power); powerAtt = std::make_unique<BA> (proc.apvts, pp->getParameterID(), power); power.onStateChange = [this] { repaint(); }; }
        addAndMakeVisible (dots); dots.onClick = [this] { showMenu(); };
        if (! I.unique && juce::String (I.params.back().id) == "out")
        {
            addAndMakeVisible (outF); outF.setSliderStyle (juce::Slider::LinearHorizontal); outF.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            outAtt = std::make_unique<SA> (proc.apvts, pid (s.type, s.inst, "out"), outF); outF.setDoubleClickReturnValue (true, 0.0); outF.onValueChange = [this] { repaint (outArea()); };
        }
        setWantsKeyboardFocus (false);
    }
    bool isOn() const { return I.type == Type::Input || power.getToggleState(); }
    virtual void tick() {}
    Slot slot; int position;

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat().reduced (3), col, isOn(), dragHot || selected, I.type == Type::Preamp ? 1 : 0);
        const auto r = getLocalBounds().reduced (14);
        if (I.type == Type::Input || I.type == Type::Output)
        { spacedText (g, I.name, r.withHeight (30).withTrimmedLeft (I.type == Type::Input ? -40 : 30).withTrimmedRight (60).toFloat(), 18, 1.2f, ui::text()); }
        else
        {
            g.setColour (ui::text()); g.setFont (font (juce::jmin (25.f, (float) getWidth() * 0.105f))); g.drawFittedText (I.name, r.withY (r.getY() + 34).withHeight (32), juce::Justification::centred, 1, 0.6f);
            if (*I.sub) spacedText (g, I.sub, r.withY (r.getY() + 66).withHeight (18).toFloat(), 13.f, 2.4f, ui::text().withAlpha (0.6f));
            if (! I.unique) { g.setColour (ui::dim()); g.setFont (font (11)); if (instCount > 1) g.drawText (juce::String (slot.inst + 1), r.withHeight (30).withTrimmedRight (34), juce::Justification::centredRight); }
        }
    }
    juce::Rectangle<int> outArea() const { return { 10, getHeight() - 46, getWidth() - 20, 34 }; }
    void resized() override { power.setBounds (12, 12, 30, 30); dots.setBounds (getWidth() - 46, 12, 34, 30); if (outAtt) outF.setBounds (outArea().withTrimmedLeft (68).withTrimmedRight (58)); layout(); }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! outAtt) return; const auto a = outArea();
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (a.getY() - 6, (float) a.getX() + 8, (float) a.getRight() - 8);
        g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (11.5f)); g.drawText ("OUT GAIN", a.withWidth (68), juce::Justification::centredLeft);
        const double v = std::abs (outF.getValue()) < 0.005 ? 0.0 : outF.getValue(); g.drawText ((v > 0 ? "+" : "") + juce::String (v, 2) + "dB", a.withTrimmedLeft (a.getWidth() - 58), juce::Justification::centredRight);
    }
    virtual void layout() {}
    // arriba (nombre): arrastrar para reordenar · resto de la tarjeta sin controles: la mano desplaza el rack
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStartOk = e.y < 90 && I.type != Type::Input; panning = ! dragStartOk; if (onSelect) onSelect (*this);
        if (panning) { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { panView = v->getViewPositionX(); panX = e.getScreenX(); } }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStartOk && e.getDistanceFromDragStart() > 6 && onDragStart) { dragStartOk = false; onDragStart (*this, e); return; }
        if (panning) if (auto* v = findParentComponentOfClass<juce::Viewport>()) { const float sc = juce::Component::getApproximateScaleFactorForComponent (this); v->setViewPosition (panView - juce::roundToInt ((float) (e.getScreenX() - panX) / juce::jmax (0.1f, sc)), 0); }
    }
    void mouseUp (const juce::MouseEvent&) override { panning = false; }
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (e.y < 90 && I.type != Type::Input ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor); }
    bool dragHot = false, selected = false; int instCount = 1; std::function<void (ModuleCard&)> onSelect;

protected:
    void showMenu()
    {
        juce::PopupMenu m;
        if (I.type != Type::Input)
        {
            m.addItem (1, isOn() ? "Desactivar" : "Activar");
            if (! I.unique) m.addItem (2, "Duplicar");
            m.addItem (4, "Restablecer valores");
            m.addSeparator(); m.addItem (3, "Eliminar");
        }
        else m.addItem (4, "Restablecer valores");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&dots), [this] (int r)
        {
            if (r == 1) power.setToggleState (! power.getToggleState(), juce::sendNotification);
            else if (r == 2 && onAction) onAction (position, "dup");
            else if (r == 3 && onAction) onAction (position, "del");
            else if (r == 4) proc.resetInstance (slot.type, slot.inst);
        });
    }
    juce::Slider& knob (juce::OwnedArray<juce::Slider>& arr, juce::OwnedArray<SA>& at, const char* pidName, juce::Colour c, std::function<juce::String (double)> fmt, bool showValue = true, bool bip = false)
    {
        auto* s = arr.add (new juce::Slider()); addAndMakeVisible (s);
        at.add (new SA (proc.apvts, pid (slot.type, slot.inst, pidName), *s)); setupKnob (*s, c, std::move (fmt), showValue, bip); s->setDoubleClickReturnValue (true, proc.param (slot.type, slot.inst, pidName)->convertFrom0to1 (proc.param (slot.type, slot.inst, pidName)->getDefaultValue()));
        return *s;
    }
    void label (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float h = 15, juce::Colour c = ui::text(), bool bold = false) { g.setColour (c); g.setFont (font (h, bold)); g.drawText (s, r, juce::Justification::centred); }

    DonatelloRackProcessor& proc; const TypeInfo& I; juce::Colour col;
    PowerButton power; DotsButton dots; std::unique_ptr<BA> powerAtt; bool dragStartOk = false, panning = false; int panView = 0, panX = 0; juce::Slider outF; std::unique_ptr<SA> outAtt;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<SA> atts;
};

// ---------------------------------------------------------------- INPUT
class InputCard : public ModuleCard
{
public:
    InputCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos), lcB (col), hcB (col)
    {
        knob (knobs, atts, "gain", col, dbFmt);
        knob (knobs, atts, "lc", col, hzFmt, false); knob (knobs, atts, "hc", col, hzFmt, false);
        for (auto* b : { &lcB, &hcB }) { addAndMakeVisible (b); b->onStateChange = [this] { repaint(); }; }
        bAtt[0] = std::make_unique<BA> (proc.apvts, pid (s.type, 0, "lcOn"), lcB); bAtt[1] = std::make_unique<BA> (proc.apvts, pid (s.type, 0, "hcOn"), hcB);
        for (int i : { 1, 2 }) knobs[i]->onValueChange = [this] { repaint(); };
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 70, 46, 140, 140);
        lcB.setBounds (16, 252, 26, 26); hcB.setBounds (16, 366, 26, 26);
        knobs[1]->setBounds (18, 280, 74, 74); knobs[2]->setBounds (18, 394, 74, 74);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 0, 188, getWidth(), 22 }, 16);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (232, 20, (float) getWidth() - 20); g.drawHorizontalLine (348, 20, (float) getWidth() - 20);
        label (g, "LOW CUT", { 46, 252, 140, 26 }, 15, lcB.getToggleState() ? ui::text() : ui::dim()); label (g, "HIGH CUT", { 46, 366, 140, 26 }, 15, hcB.getToggleState() ? ui::text() : ui::dim());
        g.setFont (font (15, true)); g.setColour (lcB.getToggleState() ? ui::text() : ui::dim()); g.drawText (hzFmt (knobs[1]->getValue()), juce::Rectangle<int> (96, 300, getWidth() - 100, 30), juce::Justification::centredLeft);
        g.setColour (hcB.getToggleState() ? ui::text() : ui::dim()); g.drawText (hzFmt (knobs[2]->getValue()), juce::Rectangle<int> (96, 414, getWidth() - 100, 30), juce::Justification::centredLeft);
    }
    PowerButton lcB, hcB; std::unique_ptr<BA> bAtt[2];
};

// ---------------------------------------------------------------- OUTPUT
class OutputCard : public ModuleCard
{
public:
    OutputCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos) { knob (knobs, atts, "gain", col, dbFmt); }
    void layout() override { knobs[0]->setBounds (getWidth() / 2 - 68, 46, 136, 136); }
    void tick() override { const float a = proc.outL.load(), b = proc.outR.load(); ml = std::max (a, ml * 0.85f); mr = std::max (b, mr * 0.85f); repaint (meterArea()); }
    juce::Rectangle<int> meterArea() const { return { 30, 236, getWidth() - 50, getHeight() - 270 }; }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 0, 184, getWidth(), 22 }, 16);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (222, 20, (float) getWidth() - 20);
        const auto m = meterArea(); const int bw = 14, x0 = m.getX() + 8;
        auto db2y = [&] (float db) { return (float) m.getBottom() - (float) m.getHeight() * juce::jlimit (0.f, 1.f, (db + 60) / 60); };
        for (int ch = 0; ch < 2; ++ch)
        {
            const int x = x0 + ch * 26; g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle ((float) x, (float) m.getY(), (float) bw, (float) m.getHeight(), 3);
            const float db = juce::Decibels::gainToDecibels (ch ? mr : ml, -60.f);
            for (float s = -60; s < db; s += 2.5f) { const auto c = s > -6 ? juce::Colour (0xffe2d4ff) : s > -18 ? juce::Colour (0xffb79cff) : juce::Colour (0xff8a63f0); g.setColour (c); g.fillRect ((float) x + 2, db2y (s + 2.5f) + 1, (float) bw - 4, db2y (s) - db2y (s + 2.5f) - 1.5f); }
            label (g, ch ? "R" : "L", { x - 4, m.getBottom() + 4, bw + 8, 18 }, 13);
        }
        g.setFont (font (11)); g.setColour (ui::dim());
        for (int d : { 0, -6, -12, -18, -24, -36, -48, -60 }) { const float y = db2y ((float) d); g.drawHorizontalLine ((int) y, (float) x0 + 60, (float) x0 + 68); g.drawText (juce::String (d), x0 + 72, (int) y - 7, 40, 14, juce::Justification::centredLeft); }
    }
    float ml = 0, mr = 0;
};

// ---------------------------------------------------------------- SWEET TRICK
class SweetCard : public ModuleCard
{
public:
    SweetCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos) { knob (knobs, atts, "amt", col, pctFmt); knobs[0]->onValueChange = [this] { repaint(); }; }
    std::array<double, 2> inputCut() const
    {
        auto val = [&] (const char* id) { auto* q = proc.param (Type::Input, 0, id); return q->convertFrom0to1 (q->getValue()); };
        return { val ("lcOn") > 0.5f ? (double) val ("lc") : 0.0, val ("hcOn") > 0.5f ? (double) val ("hc") : 0.0 };
    }
    void tick() override { const auto c = inputCut(); if (c != lastCut) { lastCut = c; repaint(); } }
    std::array<double, 2> lastCut { -1, -1 };
    void layout() override { knobs[0]->setBounds (getWidth() / 2 - 86, 104, 172, 172); }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "AMOUNT", { 0, 280, getWidth(), 24 }, 17);
        // curva de respuesta real (Pultec trick) con brillo
        const auto r = juce::Rectangle<float> (14, (float) getHeight() - 200, (float) getWidth() - 28, 130); const float a = isOn() ? (float) knobs[0]->getValue() / 100.f : 0.f;
        // curva total: truco Pultec + LOW CUT / HIGH CUT del módulo INPUT (si están activos)
        const double fsd = 48000; const auto lc = inputCut();
        std::array<dn::BiquadCoefs, 4> cuts; int nc = 0;
        if (lc[0] > 0) { cuts[(size_t) nc++] = dn::makeBiquad (dn::BqType::HighPass, lc[0], fsd, 0.5412, 0); cuts[(size_t) nc++] = dn::makeBiquad (dn::BqType::HighPass, lc[0], fsd, 1.3066, 0); }
        if (lc[1] > 0) { cuts[(size_t) nc++] = dn::makeBiquad (dn::BqType::LowPass, std::min (lc[1], fsd * 0.45), fsd, 0.5412, 0); cuts[(size_t) nc++] = dn::makeBiquad (dn::BqType::LowPass, std::min (lc[1], fsd * 0.45), fsd, 1.3066, 0); }
        juce::Path p; for (int i = 0; i <= 160; ++i) { const double f = 20 * std::pow (1000.0, i / 160.0); double db = dn::SweetTrick::responseDb (a, f); for (int k = 0; k < nc; ++k) db += dn::biquadMagDb (cuts[(size_t) k], f, fsd);
            const float x = r.getX() + r.getWidth() * (float) i / 160, y = juce::jlimit (r.getY(), r.getBottom(), r.getCentreY() - (float) db / 12 * r.getHeight() * 0.5f); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
        glowStroke (g, p, col, 2.2f, 14);
    }
};

// ---------------------------------------------------------------- DUAL COMP
class DualCard : public ModuleCard
{
public:
    DualCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos) { knob (knobs, atts, "amt", col, pctFmt); }
    void layout() override { knobs[0]->setBounds (getWidth() / 2 - 86, 104, 172, 172); }
    void tick() override { const float a = proc.grFet[slot.inst].load(), b = proc.grOpto[slot.inst].load(); f = a > f ? a : std::max (a, f - 0.6f); o = b > o ? b : std::max (b, o - 0.3f); repaint (0, 320, getWidth(), 140); }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "AMOUNT", { 0, 280, getWidth(), 24 }, 17);
        const int half = getWidth() / 2;
        for (int k = 0; k < 2; ++k)
        {
            const float gr = isOn() ? (k ? o : f) : 0.f; const int cx = k ? half + half / 2 : half / 2;
            label (g, k ? "OPTO" : "FET", { cx - 50, 360, 100, 20 }, 14);
            for (int s = 0; s < 5; ++s) { const bool lit = gr > (float) s * 2.5f + 0.3f; g.setColour (lit ? col : col.withAlpha (0.15f)); g.fillRoundedRectangle ((float) (cx - 37 + s * 15), 388, 12, 22, 2); }
            label (g, "GR " + juce::String (-gr, 1) + " dB", { cx - 60, 418, 120, 20 }, 13.5f, ui::text().withAlpha (0.85f), false);
        }
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawVerticalLine (half, 364, 438);
    }
    float f = 0, o = 0;
};

// ---------------------------------------------------------------- SILK
class SilkCard : public ModuleCard, private juce::Timer
{
public:
    SilkCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos), fft (11), win (2048, juce::dsp::WindowingFunction<float>::hann)
    {
        knob (knobs, atts, "amt", col, pctFmt); knob (knobs, atts, "mix", col, pctFmt);
        freqP = proc.param (s.type, s.inst, "freq"); listenP = proc.param (s.type, s.inst, "listen"); modeP = proc.param (s.type, s.inst, "mode"); spec.fill (-120);
        const char* nm[2] = { "DINÁMICO", "MUTE S" };
        for (int i = 0; i < 2; ++i)
        {
            auto* b = modeB.add (new juce::TextButton (juce::String::fromUTF8 (nm[i]))); addAndMakeVisible (b); b->setClickingTogglesState (false);
            b->getProperties().set ("col", (juce::int64) col.getARGB()); b->setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.85f)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111214));
            b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.8f));
            b->onClick = [this, i] { modeP->beginChangeGesture(); modeP->setValueNotifyingHost ((float) i); modeP->endChangeGesture(); syncMode(); };
        }
        syncMode();
    }
    ~SilkCard() override { if (proc.silkWatch.load() == slot.inst) proc.silkWatch = -1; }
    bool mute() const { return modeP->getValue() > 0.5f; }
    void syncMode()
    {
        const bool m = mute(); modeB[0]->setToggleState (! m, juce::dontSendNotification); modeB[1]->setToggleState (m, juce::dontSendNotification);
        knobs[1]->setVisible (m); shownMute = m; layout(); repaint();
    }
    void layout() override
    {
        const int w = (getWidth() - 32) / 2; for (int i = 0; i < 2; ++i) modeB[i]->setBounds (14 + i * (w + 4), 106, w, 24);
        if (! mute()) knobs[0]->setBounds (getWidth() / 2 - 70, 138, 140, 140);
        else { knobs[0]->setBounds (getWidth() / 4 - 48, 150, 96, 96); knobs[1]->setBounds (getWidth() * 3 / 4 - 48, 150, 96, 96); }
    }
    juce::Rectangle<float> specArea() const { return { 14, 326, (float) getWidth() - 28, (float) getHeight() - 386 }; }
    float f2x (float f) const { const auto r = specArea(); return r.getX() + r.getWidth() * std::log (f / 1000.f) / std::log (16.f); }
    float x2f (float x) const { const auto r = specArea(); return 1000.f * std::pow (16.f, juce::jlimit (0.f, 1.f, (x - r.getX()) / r.getWidth())); }
    void tick() override
    {
        proc.silkWatch = slot.inst; float tmp[4096]; const int got = proc.silkFifo[slot.inst].pull (tmp, 4096);
        for (int i = 0; i < got; ++i) { ring[(size_t) rp] = tmp[i]; rp = (rp + 1) % 2048; }
        if (got > 0)
        {
            std::array<float, 4096> d {}; for (int i = 0; i < 2048; ++i) d[(size_t) i] = ring[(size_t) ((rp + i) % 2048)];
            win.multiplyWithWindowingTable (d.data(), 2048); fft.performFrequencyOnlyForwardTransform (d.data());
            for (int i = 0; i < 1024; ++i) { const float db = juce::Decibels::gainToDecibels (d[(size_t) i] / 512.f, -120.f); spec[(size_t) i] = std::max (db, spec[(size_t) i] - 1.8f); }
        }
        if (mute() != shownMute) syncMode();
        const float g = proc.grSilk[slot.inst].load(); gr = g > gr ? g : std::max (g, gr - 0.5f);
        repaint (specArea().expanded (4, 30).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        if (! mute()) label (g, "AMOUNT", { 0, 280, getWidth(), 24 }, 17);
        else { label (g, "SENSIBILIDAD", { 0, 254, getWidth() / 2, 20 }, 12.5f); label (g, "MIX S", { getWidth() / 2, 254, getWidth() / 2, 20 }, 12.5f);
               g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String::fromUTF8 ("0% = S muteadas"), juce::Rectangle<int> (getWidth() / 2, 274, getWidth() / 2, 16), juce::Justification::centred); }
        const auto r = specArea(); g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); for (float f : { 2000.f, 3000.f, 6500.f, 10000.f }) g.drawVerticalLine ((int) f2x (f), r.getY(), r.getBottom() - 16);
        g.setFont (font (11, true)); g.setColour (ui::text().withAlpha (0.8f));
        for (auto [f, s] : std::vector<std::pair<float, const char*>> { { 1000, "1k" }, { 3000, "3k" }, { 6500, "6.5k" }, { 10000, "10k" }, { 16000, "16k" } }) g.drawText (s, (int) f2x (f) - 16, (int) r.getBottom() - 15, 32, 14, juce::Justification::centred);
        // espectro
        const float sr = (float) proc.getSampleRate() > 0 ? (float) proc.getSampleRate() : 48000.f; const float fsel = (float) freqP->convertFrom0to1 (freqP->getValue()); const float xs = f2x (fsel);
        juce::Path sp; sp.startNewSubPath (r.getX(), r.getBottom() - 16);
        for (float x = r.getX(); x <= r.getRight(); x += 2) { const float f = x2f (x); const int b = juce::jlimit (1, 1023, (int) (f / (sr / 2) * 1024)); const float db = spec[(size_t) b] + std::log2 (f / 1000) * 3; sp.lineTo (x, juce::jlimit (r.getY() + 4, r.getBottom() - 16, r.getBottom() - 16 - (db + 100) / 80 * (r.getHeight() - 20))); }
        sp.lineTo (r.getRight(), r.getBottom() - 16); sp.closeSubPath();
        g.saveState(); g.reduceClipRegion (r.toNearestInt().withRight ((int) xs)); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillPath (sp); g.restoreState();
        g.saveState(); g.reduceClipRegion (r.toNearestInt().withLeft ((int) xs)); g.setColour (juce::Colour (0xffec4899).withAlpha (0.55f + 0.4f * juce::jmin (1.f, gr / 6))); g.fillPath (sp); g.restoreState();
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawVerticalLine ((int) xs, r.getY() + 26, r.getBottom() - 16);
        const float dy = r.getY() + 46 + gr * 3; g.setColour (juce::Colours::white); g.fillEllipse (xs - 7, dy - 7, 14, 14); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (xs - 7, dy - 7, 14, 14, 1.5f);
        const auto tag = juce::Rectangle<float> (xs - 36, r.getY() + 4, 72, 20).constrainedWithin (r); g.setColour (juce::Colour (0xff141518)); g.fillRoundedRectangle (tag, 5); g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (tag, 5, 1);
        g.setColour (ui::text()); g.setFont (font (12.5f, true)); g.drawText (hzFmt (fsel), tag, juce::Justification::centred);
        if (listening) { g.setColour (ui::text()); g.setFont (font (11)); g.drawText (juce::String::fromUTF8 ("🎧 escuchando la banda"), r.withTrimmedTop (r.getHeight() - 36).withHeight (16), juce::Justification::centred); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (specArea().contains (e.position)) { listening = true; listenP->setValueNotifyingHost (1); freqP->beginChangeGesture(); setFreq (e.position.x); }
        else ModuleCard::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (listening) setFreq (e.position.x); else ModuleCard::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (listening) { listening = false; listenP->setValueNotifyingHost (0); freqP->endChangeGesture(); repaint(); } else ModuleCard::mouseUp (e); }
    void setFreq (float x) { freqP->setValueNotifyingHost (freqP->convertTo0to1 (juce::jlimit (2000.f, 12000.f, x2f (x)))); repaint(); }
private:
    void timerCallback() override {}
    juce::RangedAudioParameter *freqP, *listenP, *modeP; juce::OwnedArray<juce::TextButton> modeB; bool shownMute = false; juce::dsp::FFT fft; juce::dsp::WindowingFunction<float> win;
    std::array<float, 2048> ring {}; int rp = 0; std::array<float, 1024> spec {}; float gr = 0; bool listening = false;
};

// ---------------------------------------------------------------- TRIPLE SPACE
class TripleCard : public ModuleCard
{
public:
    TripleCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "amt", col, pctFmt);
        knob (knobs, atts, "pre", col, [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; }, false);
        knob (knobs, atts, "tone", col, [] (double v) { return std::abs (v) < 3 ? juce::String ("Neutral") : (v < 0 ? juce::String::fromUTF8 ("Cálido ") : "Brillante ") + juce::String (juce::roundToInt (std::abs (v))); }, false, true);
        knob (knobs, atts, "dec", col, [] (double v) { return juce::String (3.0 * v, 1) + " s"; }, false);
        knob (knobs, atts, "lc", col, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzFmt (v); }, false); knob (knobs, atts, "hc", col, [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzFmt (v); }, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 78, 108, 156, 156);
        knobs[4]->setBounds (10, 146, 54, 54); knobs[5]->setBounds (getWidth() - 64, 146, 54, 54);
        const int w = getWidth() / 3; for (int i = 0; i < 3; ++i) knobs[i + 1]->setBounds (i * w + w / 2 - 34, 330, 68, 68);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "AMOUNT", { 0, 280, getWidth(), 24 }, 17);
        for (int k : { 4, 5 }) { const auto kb = knobs[k]->getBounds(); label (g, k == 4 ? "LOW CUT" : "HIGH CUT", { kb.getX() - 12, kb.getBottom() + 2, kb.getWidth() + 24, 14 }, 10.5f);
            label (g, knobs[k]->getTextFromValue (knobs[k]->getValue()), { kb.getX() - 12, kb.getBottom() + 16, kb.getWidth() + 24, 14 }, 11, col.brighter (0.3f)); }
        const int w = getWidth() / 3; const char* nm[3] = { "PRE-DELAY", "TONE", "DECAY" };
        for (int i = 0; i < 3; ++i)
        {
            label (g, nm[i], { i * w, 400, w, 18 }, 12.5f);
            const auto box = juce::Rectangle<float> ((float) (i * w + 6), 424, (float) w - 12, 24); g.setColour (juce::Colour (0xff0b0c0f)); g.fillRoundedRectangle (box, 5);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (box, 5, 1); label (g, knobs[i + 1]->getTextFromValue (knobs[i + 1]->getValue()), box.toNearestInt(), 12.5f);
        }
    }
};

// ---------------------------------------------------------------- ECHOLOGY
class EchoCard : public ModuleCard
{
public:
    EchoCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        const char* a[3] = { "a1", "a2", "a3" }; const char* t[3] = { "t1", "t2", "t3" };
        for (int i = 0; i < 3; ++i)
        {
            knob (knobs, atts, a[i], col, pctFmt);
            auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (echoTimes (i), 1); cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, t[i]), *c));
        }
        tap.setButtonText ("TAP TEMPO"); addAndMakeVisible (tap); tap.setColour (juce::TextButton::textColourOffId, col); tap.setColour (juce::TextButton::buttonColourId, col.withAlpha (0.08f)); tap.getProperties().set ("col", (juce::int64) col.getARGB());
        tap.onClick = [this] { tapNow(); };
        sync.setButtonText ("SYNC"); sync.setClickingTogglesState (true); addAndMakeVisible (sync); syncAtt = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "sync"), sync);
        sync.setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.25f)); sync.setColour (juce::TextButton::textColourOnId, col); sync.onStateChange = [this] { repaint(); };
        cutK[0] = &knob (knobs, atts, "lc", col, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzFmt (v); }, false); cutK[1] = &knob (knobs, atts, "hc", col, [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzFmt (v); }, false);
        for (auto* k : cutK) k->onValueChange = [this] { repaint (0, 336, getWidth(), 56); };
    }
    void layout() override
    {
        const int w = (getWidth() - 20) / 3;
        for (int i = 0; i < 3; ++i) { knobs[i]->setBounds (10 + i * w + w / 2 - 58, 116, 116, 116); combos[i]->setBounds (10 + i * w + 8, 270, w - 16, 30); }
        tap.setBounds (24, 404, 130, 38); sync.setBounds (getWidth() - 72, 410, 56, 26);
        cutK[0]->setBounds (24, 338, 48, 48); cutK[1]->setBounds (getWidth() / 2 + 14, 338, 48, 48);
    }
    double bpm() const { return sync.getToggleState() ? proc.hostBpm.load() : (double) proc.param (slot.type, slot.inst, "bpm")->convertFrom0to1 (proc.param (slot.type, slot.inst, "bpm")->getValue()); }
    void tick() override { if (std::abs (bpm() - shown) > 0.05) { shown = bpm(); repaint (170, 398, 140, 50); } }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); const int w = (getWidth() - 20) / 3; const char* nm[3] = { "SLAPBACK", "STEREO", "LONG" };
        for (int i = 0; i < 3; ++i) label (g, nm[i], { 10 + i * w, 238, w, 22 }, 15);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (330, 24, (float) getWidth() - 24); g.drawHorizontalLine (394, 24, (float) getWidth() - 24); g.drawVerticalLine (168, 406, 440);
        for (int k = 0; k < 2; ++k) { const auto kb = cutK[k]->getBounds(); g.setColour (ui::text()); g.setFont (font (11.5f)); g.drawText (k ? "HIGH CUT" : "LOW CUT", kb.getRight() + 8, kb.getY() + 6, 100, 16, juce::Justification::centredLeft);
            g.setColour (col.brighter (0.3f)); g.setFont (font (13)); g.drawText (cutK[k]->getTextFromValue (cutK[k]->getValue()), kb.getRight() + 8, kb.getY() + 24, 100, 16, juce::Justification::centredLeft); }
        g.setColour (ui::text()); g.setFont (font (26, true)); g.drawText (juce::String (shown, 1), 182, 404, 90, 38, juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (font (13, true)); g.drawText ("BPM", 262, 410, 40, 30, juce::Justification::centredLeft);
    }
private:
    void tapNow()
    {
        const double now = juce::Time::getMillisecondCounterHiRes(); if (! taps.empty() && now - taps.back() > 2000) taps.clear(); taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin());
        if (taps.size() >= 2) { const double bpmv = juce::jlimit (40.0, 240.0, 60000.0 / ((taps.back() - taps.front()) / (double) (taps.size() - 1)));
            auto* b = proc.param (slot.type, slot.inst, "bpm"); b->setValueNotifyingHost (b->convertTo0to1 ((float) bpmv)); sync.setToggleState (false, juce::sendNotification); }
    }
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt; juce::TextButton tap, sync; std::unique_ptr<BA> syncAtt; std::vector<double> taps; double shown = 0; juce::Slider* cutK[2] {};
};


// ---------------------------------------------------------------- PREAMP 1073
class PreampCard : public ModuleCard
{
public:
    PreampCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        auto& g = knob (knobs, atts, "gain", juce::Colour (0xffdc2626), [] (double v) { return juce::String (juce::roundToInt (v)); }, false);
        g.getProperties().set ("red", true);
        for (auto* id : { "low", "mid", "high" }) knob (knobs, atts, id, col, [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }, false, true);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 62, 112, 124, 124);
        const int w = (getWidth() - 20) / 3; for (int i = 0; i < 3; ++i) knobs[i + 1]->setBounds (10 + i * w + w / 2 - 32, 336, 64, 64);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        // escala de ganancia alrededor de la perilla roja (20–70 dB, pasos de 5)
        const auto c = knobs[0]->getBounds().toFloat().getCentre(); const float r = 82;
        for (int v = 20; v <= 70; v += 5)
        {
            const float a = juce::MathConstants<float>::pi * (1.25f + 1.5f * (float) (v - 20) / 50.f);
            g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (12.5f, true));
            g.drawText (juce::String (v), juce::Rectangle<float> (c.x + r * std::sin (a) - 14, c.y - r * std::cos (a) - 8, 28, 16), juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.fillEllipse (c.x + (r - 16) * std::sin (a) - 1.6f, c.y - (r - 16) * std::cos (a) - 1.6f, 3.2f, 3.2f);
        }
        label (g, "GAIN", { 0, 262, getWidth(), 22 }, 16);
        const int w = (getWidth() - 20) / 3; const char* nm[3] = { "LOW", "MID", "HIGH" };
        for (int i = 0; i < 3; ++i)
        {
            label (g, "-16", { 10 + i * w + 2, 404, w / 2 - 2, 14 }, 10.5f, ui::dim(), false); label (g, "+16", { 10 + i * w + w / 2, 404, w / 2 - 2, 14 }, 10.5f, ui::dim(), false);
            label (g, nm[i], { 10 + i * w, 422, w, 20 }, 14.5f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (304, 24, (float) getWidth() - 24);
    }
};

// ---------------------------------------------------------------- PITCH FIX
class PitchCard : public ModuleCard
{
public:
    PitchCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "speed", col, pctFmt); knob (knobs, atts, "human", col, pctFmt); knob (knobs, atts, "amt", col, pctFmt);
        for (int i = 0; i < 2; ++i) { auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (echoTimes (3 + i), 1); cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, i ? "scale" : "key"), *c)); }
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 74, 100, 148, 148);
        const int w = getWidth() / 2; combos[0]->setBounds (14, 312, w - 22, 30); combos[1]->setBounds (w + 8, 312, w - 22, 30);
        knobs[1]->setBounds (w / 2 - 36, 352, 72, 72); knobs[2]->setBounds (w + w / 2 - 36, 352, 72, 72);
    }
    void tick() override
    {
        const float a = proc.pf[slot.inst].noteIn.load(), b = proc.pf[slot.inst].noteOut.load();
        if (std::abs (a - shownIn) > 0.02f || b != shownOut) { shownIn = a; shownOut = b; repaint (50, 12, getWidth() - 100, 30); }
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "RETUNE SPEED", { 0, 252, getWidth(), 22 }, 15);
        const int w = getWidth() / 2; label (g, "KEY", { 0, 290, w, 18 }, 13); label (g, "SCALE", { w, 290, w, 18 }, 13);
        label (g, "HUMANIZE", { 0, 426, w, 18 }, 12.5f); label (g, "AMOUNT", { w, 426, w, 18 }, 12.5f);
        // nota detectada → nota corregida
        static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        auto noteName = [] (float m) { const int k = (int) std::lround (m); return juce::String (nm[((k % 12) + 12) % 12]) + juce::String (k / 12 - 1); };
        juce::String t = shownIn < 0 || ! isOn() ? juce::String::fromUTF8 ("—") : noteName (shownOut) + "  " + juce::String (juce::roundToInt ((shownIn - shownOut) * 100)) + " ct";
        g.setColour (col.withAlpha (0.95f)); g.setFont (font (14, true)); g.drawText (t, getLocalBounds().withY (18).withHeight (20), juce::Justification::centred);
    }
private:
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt; float shownIn = -1, shownOut = -1;
};

// ---------------------------------------------------------------- HARMONIC EXCITER
class ExciterCard : public ModuleCard
{
public:
    ExciterCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "amt", col, pctFmt); knob (knobs, atts, "drive", col, [] (double v) { return "+" + juce::String (v, 1) + " dB"; }, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        const char* ids[3] = { "tube", "bass", "air" }; const char* nm[3] = { "TUBE", "BASS", "AIR" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = btns.add (new juce::TextButton (nm[i])); b->setClickingTogglesState (true); addAndMakeVisible (b);
            b->getProperties().set ("col", (juce::int64) col.getARGB()); b->setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.85f)); b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
            b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.8f)); bAtt.add (new BA (proc.apvts, pid (s.type, s.inst, ids[i]), *b)); b->onStateChange = [this] { repaint(); };
        }
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 74, 98, 148, 148); knobs[1]->setBounds (18, 300, 64, 64);
        const int w = (getWidth() - 36) / 3; for (int i = 0; i < 3; ++i) btns[i]->setBounds (14 + i * (w + 4), 266, w, 26);
    }
    void tick() override { const float d = isOn() ? proc.hxDrive[slot.inst].load() : 0.f; lvl += (d - lvl) * 0.35f; repaint (curveArea().expanded (8).toNearestInt()); }
    juce::Rectangle<float> curveArea() const { return { 94, 298, (float) getWidth() - 110, 96 }; }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "MIX", { 0, 244, getWidth(), 20 }, 15); label (g, "DRIVE", { 10, 366, 80, 16 }, 11.5f);
        // curva de transferencia real y punto que sigue el nivel que entra a la saturación
        const auto r = curveArea(); g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle (r, 6);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight()); g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());
        const float asym = btns[0]->getToggleState() ? 1.f : 0.f, range = 3.f;
        juce::Path p; for (int k = 0; k <= 60; ++k) { const float x = -range + 2 * range * (float) k / 60, y = dn::Exciter::curve (x, asym); const float px = r.getX() + r.getWidth() * (float) k / 60, py = r.getCentreY() - y / 1.2f * r.getHeight() * 0.45f; k ? p.lineTo (px, py) : p.startNewSubPath (px, py); }
        ui::glowStroke (g, p, col, 1.8f, 6);
        const float x = juce::jlimit (0.f, range, lvl), px = r.getCentreX() + x / range * r.getWidth() * 0.5f, py = r.getCentreY() - dn::Exciter::curve (x, asym) / 1.2f * r.getHeight() * 0.45f;
        g.setColour (juce::Colours::white); g.fillEllipse (px - 4, py - 4, 8, 8);
    }
private:
    juce::OwnedArray<juce::TextButton> btns; juce::OwnedArray<BA> bAtt; float lvl = 0;
};

// ---------------------------------------------------------------- NOISE REDUCTION
class NoiseCard : public ModuleCard
{
public:
    NoiseCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos) { knob (knobs, atts, "amt", col, pctFmt); knob (knobs, atts, "sens", col, pctFmt); }
    void layout() override { knobs[0]->setBounds (getWidth() / 2 - 80, 100, 160, 160); knobs[1]->setBounds (getWidth() / 2 - 34, 296, 68, 68); }
    void tick() override { const float r = isOn() ? -proc.nrRed[slot.inst].load() : 0.f; red = r > red ? red + (r - red) * 0.5f : std::max (r, red - 0.8f); repaint (0, 380, getWidth(), 76); }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "AMOUNT", { 0, 264, getWidth(), 22 }, 16); label (g, "SENSITIVITY", { 0, 364, getWidth(), 16 }, 11.5f);
        // medidor de reducción tipo NS1: los segmentos se encienden en rojo según cuánto se atenúa (0 … −40 dB)
        // la barra va de 0 a la reducción máxima que permite AMOUNT: en silencio total se llena entera
        const float a = (float) knobs[0]->getValue() / 100.f, maxRed = 4 + 26 * a + 12 * a, frac = juce::jlimit (0.f, 1.f, red / maxRed);
        const auto m = juce::Rectangle<float> (18, 392, (float) getWidth() - 36, 14); const int seg = 20; const float sw = m.getWidth() / seg;
        for (int k = 0; k < seg; ++k)
        {
            const bool lit = frac > ((float) k + 0.5f) / seg; const auto c = juce::Colour (0xffff3b30);
            g.setColour (lit ? c : juce::Colour (0xff2a1514)); g.fillRoundedRectangle (m.getX() + (float) k * sw + 1, m.getY(), sw - 2, m.getHeight(), 2);
            if (lit) { g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (m.getX() + (float) k * sw - 1, m.getY() - 2, sw + 2, m.getHeight() + 4, 3); }
        }
        g.setFont (font (10)); g.setColour (ui::dim()); for (int k = 0; k <= 4; ++k) { const float d = maxRed * (float) k / 4; g.drawText (k ? juce::String (-juce::roundToInt (d)) : juce::String ("0"), (int) (m.getX() + m.getWidth() * (float) k / 4) - 14, (int) m.getBottom() + 2, 28, 12, juce::Justification::centred); }
        const bool mute = frac > 0.97f;
        label (g, mute ? juce::String ("MUTE") : juce::String::fromUTF8 ("REDUCCIÓN  ") + juce::String (-red, 1) + " dB", { 0, 424, getWidth(), 20 }, mute ? 15.f : 12.f, mute ? juce::Colour (0xffff453a) : ui::text().withAlpha (0.85f), mute);
    }
private:
    float red = 0;
};

inline std::unique_ptr<ModuleCard> makeCard (DonatelloRackProcessor& p, Slot s, int pos)
{
    switch (s.type)
    {
        case Type::Input: return std::make_unique<InputCard> (p, s, pos);
        case Type::Output: return std::make_unique<OutputCard> (p, s, pos);
        case Type::Sweet: return std::make_unique<SweetCard> (p, s, pos);
        case Type::Dual: return std::make_unique<DualCard> (p, s, pos);
        case Type::Silk: return std::make_unique<SilkCard> (p, s, pos);
        case Type::Triple: return std::make_unique<TripleCard> (p, s, pos);
        case Type::Echo: return std::make_unique<EchoCard> (p, s, pos);
        case Type::Preamp: return std::make_unique<PreampCard> (p, s, pos);
        case Type::PitchFix: return std::make_unique<PitchCard> (p, s, pos);
        case Type::Exciter: return std::make_unique<ExciterCard> (p, s, pos);
        case Type::NoiseRed: return std::make_unique<NoiseCard> (p, s, pos);
        default: return nullptr;
    }
}

} // namespace ui
