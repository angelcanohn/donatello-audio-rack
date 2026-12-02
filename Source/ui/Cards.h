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
// curva real de LOW CUT / HIGH CUT del módulo INPUT (la usan INPUT y SWEET TRICK)
inline std::vector<dn::BiquadCoefs> inputCutCoefs (DonatelloRackProcessor& proc, double fs)
{
    auto val = [&] (const char* id) { auto* q = proc.param (Type::Input, 0, id); return (double) q->convertFrom0to1 (q->getValue()); };
    std::vector<dn::BiquadCoefs> v; int n = 0;
    if (val ("lcOn") > 0.5) { const auto c = dn::InputStage::cut (true, val ("lc"), juce::roundToInt (val ("lcSl")), fs, n); for (int k = 0; k < n; ++k) v.push_back (c[(size_t) k]); }
    if (val ("hcOn") > 0.5) { const auto c = dn::InputStage::cut (false, std::min (val ("hc"), fs * 0.45), juce::roundToInt (val ("hcSl")), fs, n); for (int k = 0; k < n; ++k) v.push_back (c[(size_t) k]); }
    return v;
}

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
        lcSl = proc.param (Type::Input, 0, "lcSl"); hcSl = proc.param (Type::Input, 0, "hcSl");
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 56, 40, 112, 112);
        lcB.setBounds (16, 270, 24, 24); hcB.setBounds (16, 384, 24, 24);
        knobs[1]->setBounds (18, 298, 64, 64); knobs[2]->setBounds (18, 412, 64, 64);
    }
    juce::Rectangle<float> curveArea() const { return { 14, 182, (float) getWidth() - 28, 70 }; }
    // botones de pendiente: 6 · 12 · 24 dB/oct
    juce::Rectangle<float> slopeBtn (int which, int k) const { const float y = which ? 452.f : 338.f, w = 30; return { 88 + (float) k * (w + 4), y, w, 18 }; }
    int slopeOf (int which) const { auto* q = which ? hcSl : lcSl; return juce::roundToInt (q->convertFrom0to1 (q->getValue())); }
    void tick() override { const int a = slopeOf (0), b = slopeOf (1); if (a != sA || b != sB) { sA = a; sB = b; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int w = 0; w < 2; ++w) for (int k = 0; k < 3; ++k) if (slopeBtn (w, k).contains (e.position))
        { auto* q = w ? hcSl : lcSl; q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) k)); q->endChangeGesture(); repaint(); return; }
        ModuleCard::mouseUp (e);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 0, 152, getWidth(), 20 }, 15);
        // curva resultante (como un ecualizador): campana ancha con 6 dB/oct, cortes más secos con 12 / 24
        { const auto r = curveArea(); g.setColour (juce::Colour (0xff0b0c0e)); g.fillRoundedRectangle (r, 8); g.setColour (juce::Colours::white.withAlpha (0.06f));
          for (double f : { 100.0, 1000.0, 10000.0 }) { const float x = r.getX() + r.getWidth() * (float) (std::log (f / 20) / std::log (1000.0)); g.drawVerticalLine ((int) x, r.getY() + 3, r.getBottom() - 3); }
          const float y0 = r.getY() + 16; g.drawHorizontalLine ((int) y0, r.getX() + 3, r.getRight() - 3);
          const auto cs = inputCutCoefs (proc, 48000); juce::Path p, fill;
          for (int i = 0; i <= 120; ++i) { const double f = 20 * std::pow (1000.0, i / 120.0); double db = 0; for (auto& c : cs) db += dn::biquadMagDb (c, f, 48000);
              const float x = r.getX() + r.getWidth() * (float) i / 120, y = juce::jlimit (r.getY() + 2, r.getBottom() - 2, y0 - (float) db / 24 * (r.getHeight() - 20)); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
          fill = p; fill.lineTo (r.getRight(), r.getBottom()); fill.lineTo (r.getX(), r.getBottom()); fill.closeSubPath();
          g.setColour (col.withAlpha (0.10f)); g.fillPath (fill); glowStroke (g, p, col, 2.f, 8);
          g.setColour (ui::dim()); g.setFont (font (9)); for (auto [f, t] : std::vector<std::pair<double, const char*>> { { 100, "100" }, { 1000, "1k" }, { 10000, "10k" } }) { const float x = r.getX() + r.getWidth() * (float) (std::log (f / 20) / std::log (1000.0)); g.drawText (t, juce::Rectangle<float> (x - 14, r.getBottom() - 12, 28, 10), juce::Justification::centred); } }
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (262, 20, (float) getWidth() - 20); g.drawHorizontalLine (376, 20, (float) getWidth() - 20);
        label (g, "LOW CUT", { 44, 270, 140, 24 }, 14, lcB.getToggleState() ? ui::text() : ui::dim()); label (g, "HIGH CUT", { 44, 384, 140, 24 }, 14, hcB.getToggleState() ? ui::text() : ui::dim());
        g.setFont (font (15, true)); g.setColour (lcB.getToggleState() ? ui::text() : ui::dim()); g.drawText (hzFmt (knobs[1]->getValue()), juce::Rectangle<int> (88, 306, getWidth() - 92, 26), juce::Justification::centredLeft);
        g.setColour (hcB.getToggleState() ? ui::text() : ui::dim()); g.drawText (hzFmt (knobs[2]->getValue()), juce::Rectangle<int> (88, 420, getWidth() - 92, 26), juce::Justification::centredLeft);
        for (int w = 0; w < 2; ++w)
        {
            const bool en = (w ? hcB : lcB).getToggleState(); const int cur = slopeOf (w);
            for (int k = 0; k < 3; ++k)
            {
                const auto r = slopeBtn (w, k); const bool sel = k == cur;
                g.setColour (sel ? col.withAlpha (en ? 0.9f : 0.35f) : juce::Colour (0xff23262c)); g.fillRoundedRectangle (r, 5);
                g.setColour (sel ? juce::Colour (0xff0e1012) : (en ? ui::text().withAlpha (0.8f) : ui::dim())); g.setFont (font (11, true)); g.drawText (juce::String (dn::InputStage::kSlopeDb[k]), r, juce::Justification::centred);
            }
            g.setColour (ui::dim()); g.setFont (font (9)); g.drawText ("dB/oct", juce::Rectangle<float> (88, slopeBtn (w, 0).getBottom() + 1, 100, 11), juce::Justification::centredLeft);
        }
    }
    PowerButton lcB, hcB; std::unique_ptr<BA> bAtt[2]; juce::RangedAudioParameter *lcSl = nullptr, *hcSl = nullptr; int sA = -1, sB = -1;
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
    juce::String inputSig() const { juce::String k; for (const char* id : { "lcOn", "lc", "lcSl", "hcOn", "hc", "hcSl" }) k << proc.param (Type::Input, 0, id)->getValue() << ";"; return k; }
    void tick() override { const auto c = inputSig(); if (c != lastCut) { lastCut = c; repaint(); } }
    juce::String lastCut;
    void layout() override { knobs[0]->setBounds (getWidth() / 2 - 86, 104, 172, 172); }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "AMOUNT", { 0, 280, getWidth(), 24 }, 17);
        // curva de respuesta real (Pultec trick) con brillo
        const auto r = juce::Rectangle<float> (14, (float) getHeight() - 200, (float) getWidth() - 28, 130); const float a = isOn() ? (float) knobs[0]->getValue() / 100.f : 0.f;
        // curva total: truco Pultec + LOW CUT / HIGH CUT del módulo INPUT (si están activos)
        const double fsd = 48000; const auto cuts = inputCutCoefs (proc, fsd); const int nc = (int) cuts.size();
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
        knob (knobs, atts, "speed", col, pctFmt); knob (knobs, atts, "human", col, pctFmt); knob (knobs, atts, "amt", col, pctFmt); knob (knobs, atts, "drift", kDrift, pctFmt);
        knobs[3]->onValueChange = [this] { repaint(); };
        for (int i = 0; i < 2; ++i) { auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (echoTimes (3 + i), 1); cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, i ? "scale" : "key"), *c)); }
    }
    static inline const juce::Colour kIn { 0xff9b5cff }, kOut { 0xff2fe6ff }, kDrift { 0xffa56bff };
    juce::Rectangle<float> graph() const { return { 14, 96, (float) getWidth() - 28, 104 }; }
    juce::Rectangle<float> mini() const { return { (float) getWidth() - 78, 214, 62, 70 }; }
    void layout() override
    {
        knobs[0]->setBounds (24, 206, 104, 104);                     // RETUNE SPEED
        knobs[3]->setBounds (getWidth() - 160, 214, 68, 68);         // DRIFT
        const int w = getWidth() / 2; combos[0]->setBounds (14, 350, w - 22, 28); combos[1]->setBounds (w + 8, 350, w - 22, 28);
        knobs[1]->setBounds (w / 2 - 30, 384, 60, 60); knobs[2]->setBounds (w + w / 2 - 30, 384, 60, 60);
    }
    void tick() override
    {
        const float a = proc.pf[slot.inst].noteIn.load(), b = proc.pf[slot.inst].noteOut.load(); const int hw = proc.pf[slot.inst].hW.load();
        if (std::abs (a - shownIn) > 0.02f || b != shownOut || hw != shownW) { shownIn = a; shownOut = b; shownW = hw; repaint (graph().toNearestInt().expanded (2)); repaint (50, 12, getWidth() - 100, 30); }
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        const float zone = dn::PitchFix::zoneSemis ((float) knobs[3]->getValue() / 100.f) * 100;   // cents
        // ---- vista en vivo: voz original (violeta) y corregida (cian) respecto a la nota objetivo, con la zona DRIFT
        { const auto r = graph(); g.setColour (juce::Colour (0xff0a0b0e)); g.fillRoundedRectangle (r, 8); g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (r, 8, 1);
          const auto in = r.reduced (30, 8).withTrimmedRight (-22); const float cy = in.getCentreY(), sc = in.getHeight() / 2 / 60.f;   // ±60 cents
          auto yOf = [&] (float c) { return cy - juce::jlimit (-60.f, 60.f, c) * sc; };
          g.setColour (juce::Colours::white.withAlpha (0.05f)); for (float c : { -50.f, 50.f }) g.drawHorizontalLine ((int) yOf (c), in.getX(), in.getRight());
          for (int k = 1; k < 8; ++k) g.drawVerticalLine ((int) (in.getX() + in.getWidth() * (float) k / 8), in.getY(), in.getBottom());
          if (zone > 0.5f) { const juce::Rectangle<float> zr (in.getX(), yOf (zone), in.getWidth(), yOf (-zone) - yOf (zone)); g.setColour (kDrift.withAlpha (0.13f)); g.fillRect (zr); g.setColour (kDrift.withAlpha (0.35f)); g.drawHorizontalLine ((int) zr.getY(), in.getX(), in.getRight()); g.drawHorizontalLine ((int) zr.getBottom(), in.getX(), in.getRight()); }
          g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawHorizontalLine ((int) cy, in.getX(), in.getRight());
          g.setColour (ui::dim()); g.setFont (font (9)); for (auto [c, t] : std::vector<std::pair<float, const char*>> { { 50, "+50" }, { 0, "0" }, { -50, "-50" } }) g.drawText (t, juce::Rectangle<float> (r.getX() + 2, yOf (c) - 6, 26, 12), juce::Justification::centredRight);
          // historial (~1,6 s)
          auto& pf = proc.pf[slot.inst]; const int H = dn::PitchFix::HN, wr = pf.hW.load (std::memory_order_acquire);
          const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0; const int N = std::min (H - 1, (int) (1.6 * sr / dn::PitchFix::HOP + 0.5));
          for (int pass = 0; pass < 2; ++pass)
          {
            juce::Path p; bool pen = false;
            for (int k = 0; k < N; ++k)
            {
                const int idx = ((wr - N + k) % H + H) % H; const float v = (pass ? pf.hOut : pf.hIn)[(size_t) idx].load (std::memory_order_relaxed);
                const float x = in.getX() + in.getWidth() * (float) k / (float) (N - 1);
                if (v <= dn::PitchFix::kUnvoiced + 1 || ! isOn()) { pen = false; continue; }
                const float y = yOf (v); if (! pen) { p.startNewSubPath (x, y); pen = true; } else p.lineTo (x, y);
            }
            if (pass) glowStroke (g, p, kOut, 2.f, 8); else { g.setColour (kIn.withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
          }
          // nota objetivo y desviación actual
          static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
          const bool v = shownIn >= 0 && isOn(); const int k = (int) std::lround (shownOut);
          g.setFont (font (13, true)); g.setColour (v ? ui::text() : ui::dim()); g.drawText (v ? juce::String (nm[((k % 12) + 12) % 12]) + juce::String (k / 12 - 1) : juce::String::fromUTF8 ("—"), juce::Rectangle<float> (r.getRight() - 64, r.getY() + 4, 58, 16), juce::Justification::centredRight);
          if (v) { g.setFont (font (10, true)); g.setColour (kIn); const int ct = juce::roundToInt ((shownIn - shownOut) * 100); g.drawText ((ct > 0 ? "+" : "") + juce::String (ct) + " ct", juce::Rectangle<float> (r.getRight() - 64, r.getBottom() - 18, 58, 14), juce::Justification::centredRight); }
          // leyenda
          g.setFont (font (9.5f)); g.setColour (kIn); g.fillRect (r.getX() + 34, r.getY() + 9, 10.f, 2.f); g.drawText ("VOZ", juce::Rectangle<float> (r.getX() + 47, r.getY() + 3, 40, 14), juce::Justification::centredLeft);
          g.setColour (kOut); g.fillRect (r.getX() + 76, r.getY() + 9, 10.f, 2.f); g.drawText ("CORREGIDA", juce::Rectangle<float> (r.getX() + 89, r.getY() + 3, 80, 14), juce::Justification::centredLeft); }
        // ---- etiquetas
        label (g, "RETUNE SPEED", { 0, 312, 152, 18 }, 12.5f);
        { const auto d = knobs[3]->getBounds(); label (g, "DRIFT", { d.getX() - 20, d.getBottom() + 2, d.getWidth() + 40, 16 }, 12.5f);
          g.setColour (kDrift); g.setFont (font (11, true)); g.drawText (juce::String (juce::roundToInt (knobs[3]->getValue())) + "%  ±" + juce::String (juce::roundToInt (zone)) + " ct", juce::Rectangle<int> (d.getX() - 30, d.getBottom() + 18, d.getWidth() + 60, 14), juce::Justification::centred); }
        // ---- mini indicador DRIFT: nota objetivo al centro, zona de tolerancia y una onda de voz (dentro = libre, fuera = se corrige)
        { const auto m = mini(); g.setColour (juce::Colour (0xff0a0b0e)); g.fillRoundedRectangle (m, 6); g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (m, 6, 1);
          const float cy = m.getCentreY(), half = m.getHeight() / 2 - 6, zh = half * zone / 45.f;
          if (zh > 0.5f) { g.setColour (kDrift.withAlpha (0.22f)); g.fillRect (m.getX() + 3, cy - zh, m.getWidth() - 6, zh * 2); g.setColour (kDrift.withAlpha (0.6f)); g.drawHorizontalLine ((int) (cy - zh), m.getX() + 3, m.getRight() - 3); g.drawHorizontalLine ((int) (cy + zh), m.getX() + 3, m.getRight() - 3); }
          g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawHorizontalLine ((int) cy, m.getX() + 3, m.getRight() - 3);
          for (int i = 0; i < 60; ++i)
          {
            const float u0 = (float) i / 60, u1 = (float) (i + 1) / 60; auto yw = [&] (float u) { return cy - half * 0.8f * std::sin (u * 9.4f) * (0.55f + 0.45f * std::sin (u * 2.3f + 1)); };
            const float y0 = yw (u0), y1 = yw (u1); const bool inside = std::abs (y0 - cy) <= zh + 0.5f;
            g.setColour (inside ? kOut : kIn.withAlpha (0.55f)); g.drawLine (m.getX() + 4 + u0 * (m.getWidth() - 8), y0, m.getX() + 4 + u1 * (m.getWidth() - 8), y1, inside ? 1.8f : 1.2f);
          }
          g.setColour (ui::dim()); g.setFont (font (8.5f)); g.drawText ("ZONA LIBRE", m.withY (m.getBottom() + 1).withHeight (11), juce::Justification::centred); }
        const int w = getWidth() / 2; label (g, "KEY", { 0, 332, w, 16 }, 12); label (g, "SCALE", { w, 332, w, 16 }, 12);
        label (g, "HUMANIZE", { 0, 444, w, 14 }, 11); label (g, "AMOUNT", { w, 444, w, 14 }, 11);
    }
private:
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt; float shownIn = -1, shownOut = -1; int shownW = -1;
};

// ---------------------------------------------------------------- HARMONIC EXCITER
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


// ---------------------------------------------------------------- QUAD BLEND
namespace qb {
using G = juce::Graphics; using RF = juce::Rectangle<float>; using C = juce::Colour;
constexpr float A0 = juce::MathConstants<float>::pi * 1.25f, A1 = juce::MathConstants<float>::pi * 2.75f;
inline juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }

inline void screw (G& g, juce::Point<float> c, float r = 5.5f)
{
    juce::ColourGradient gr (C (0xff9a9ca0), c.x - r * 0.5f, c.y - r * 0.6f, C (0xff2b2c2f), c.x + r * 0.6f, c.y + r * 0.7f, true); g.setGradientFill (gr); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (C (0xff111214)); g.drawLine (c.x - r * 0.65f, c.y - r * 0.3f, c.x + r * 0.65f, c.y + r * 0.3f, 1.4f); g.drawLine (c.x - r * 0.3f, c.y + r * 0.65f, c.x + r * 0.3f, c.y - r * 0.65f, 1.4f);
}
inline void screws (G& g, RF r) { const float m = 12; for (auto p : { r.getTopLeft() + juce::Point<float> (m, m), r.getTopRight() + juce::Point<float> (-m, m), r.getBottomLeft() + juce::Point<float> (m, -m), r.getBottomRight() + juce::Point<float> (-m, -m) }) screw (g, p); }
inline void brushed (G& g, RF r, C a, C b, int seed, float alpha = 0.10f)
{
    juce::ColourGradient gr (a, r.getX(), r.getY(), b, r.getX(), r.getBottom(), false); gr.addColour (0.45, a.interpolatedWith (b, 0.35f).brighter (0.08f)); g.setGradientFill (gr); g.fillRect (r);
    juce::Random rnd (seed); for (float y = r.getY(); y < r.getBottom(); y += 1.f) { g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (rnd.nextFloat() * alpha)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); }
}
inline void grille (G& g, RF r, int n, C c = C (0xff8f9196))
{
    const float h = r.getHeight() / (float) n;
    for (int i = 0; i < n; ++i) { const RF s (r.getX(), r.getY() + (float) i * h + h * 0.25f, r.getWidth(), h * 0.5f);
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (s.translated (0, 1), s.getHeight() / 2); juce::ColourGradient gg (c.brighter (0.4f), s.getX(), s.getY(), c.darker (0.6f), s.getX(), s.getBottom(), false); g.setGradientFill (gg); g.fillRoundedRectangle (s, s.getHeight() / 2); }
}
inline void lamp (G& g, juce::Point<float> c, float r, C col, float lit)
{
    g.setColour (C (0xff0d0d0f)); g.fillEllipse (c.x - r - 3, c.y - r - 3, 2 * r + 6, 2 * r + 6);
    juce::ColourGradient rim (C (0xffb08a4a), c.x, c.y - r - 3, C (0xff3a2c16), c.x, c.y + r + 3, false); g.setGradientFill (rim); g.drawEllipse (c.x - r - 2, c.y - r - 2, 2 * r + 4, 2 * r + 4, 1.6f);
    if (lit > 0.02f) { juce::ColourGradient halo (col.withAlpha (0.55f * lit), c.x, c.y, col.withAlpha (0.f), c.x + r * 3.2f, c.y, true); g.setGradientFill (halo); g.fillEllipse (c.x - r * 3.2f, c.y - r * 3.2f, r * 6.4f, r * 6.4f); }
    juce::ColourGradient b (col.brighter (0.9f).interpolatedWith (col.darker (1.5f), 1 - lit), c.x - r * 0.3f, c.y - r * 0.4f, col.darker (0.3f + (1 - lit)), c.x + r, c.y + r, true); g.setGradientFill (b); g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (0.35f + 0.4f * lit)); g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.5f, r * 0.35f);
}
// posición de la aguja (0 = izquierda, 1 = derecha) para una reducción en dB, con la escala 20·10·7·5·3·2·1·0
inline float vuPos (float gr)
{
    static const float d[8] = { 0, 1, 2, 3, 5, 7, 10, 20 }, u[8] = { 1.f, 0.8f, 0.66f, 0.55f, 0.42f, 0.32f, 0.2f, 0.02f };
    gr = juce::jlimit (0.f, 20.f, gr); for (int i = 0; i < 7; ++i) if (gr <= d[i + 1]) return u[i] + (u[i + 1] - u[i]) * (gr - d[i]) / (d[i + 1] - d[i]); return u[7];
}
// medidor de aguja: face = color de la esfera; arched = esfera con arco superior (estilo WARMTH)
inline void vu (G& g, RF r, C face, float gr, bool arched, bool lampInside = false)
{
    juce::Path bez; if (arched) { bez.startNewSubPath (r.getX(), r.getBottom()); bez.lineTo (r.getX(), r.getY() + r.getHeight() * 0.3f); bez.quadraticTo (r.getCentreX(), r.getY() - r.getHeight() * 0.18f, r.getRight(), r.getY() + r.getHeight() * 0.3f); bez.lineTo (r.getRight(), r.getBottom()); bez.closeSubPath(); }
    else bez.addRoundedRectangle (r, 6);
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 10, { 0, 3 }).drawForPath (g, bez);
    g.setColour (C (0xff0c0c0e)); g.fillPath (bez); g.setColour (juce::Colours::white.withAlpha (0.12f)); g.strokePath (bez, juce::PathStrokeType (1.2f));
    const RF f = r.reduced (7, arched ? 8 : 7); juce::Path fp; if (arched) { fp.startNewSubPath (f.getX(), f.getBottom()); fp.lineTo (f.getX(), f.getY() + f.getHeight() * 0.3f); fp.quadraticTo (f.getCentreX(), f.getY() - f.getHeight() * 0.16f, f.getRight(), f.getY() + f.getHeight() * 0.3f); fp.lineTo (f.getRight(), f.getBottom()); fp.closeSubPath(); } else fp.addRoundedRectangle (f, 3);
    juce::ColourGradient fg (face.brighter (0.25f), f.getCentreX(), f.getY() + f.getHeight() * 0.3f, face.darker (0.45f), f.getX(), f.getBottom(), true); g.setGradientFill (fg); g.fillPath (fp);
    g.saveState(); g.reduceClipRegion (fp);
    const juce::Point<float> pv (f.getCentreX(), f.getBottom() + f.getHeight() * 0.42f); const float rad = f.getHeight() * 1.05f, span = 0.95f;
    auto ang = [&] (float u) { return -span / 2 + span * u; };
    juce::Path sc; sc.addCentredArc (pv.x, pv.y, rad, rad, 0, ang (0), ang (1), true); g.setColour (C (0xff1d160d).withAlpha (0.85f)); g.strokePath (sc, juce::PathStrokeType (1.2f));
    { juce::Path red; red.addCentredArc (pv.x, pv.y, rad - 1.5f, rad - 1.5f, 0, ang (0.86f), ang (1), true); g.setColour (C (0xffc8231a)); g.strokePath (red, juce::PathStrokeType (3.f)); }
    g.setFont (font (juce::jmax (9.f, f.getHeight() * 0.15f), true));
    for (int v : { 20, 10, 7, 5, 3, 2, 1, 0 })
    {
        const float a = ang (vuPos ((float) v)); g.setColour (C (0xff1d160d)); g.drawLine ({ polar (pv, rad, a), polar (pv, rad + 5, a) }, 1.2f);
        const auto t = polar (pv, rad + 13, a); g.drawText (juce::String (v), RF (t.x - 10, t.y - 7, 20, 14), juce::Justification::centred);
    }
    g.setColour (C (0xff1d160d)); g.setFont (font (juce::jmax (10.f, f.getHeight() * 0.19f), true)); g.drawText ("GR", RF (f.getCentreX() - 20, pv.y - rad * 0.62f, 40, 16), juce::Justification::centred);
    const float a = ang (vuPos (gr)); g.setColour (C (0xff120d08)); g.drawLine ({ polar (pv, rad * 0.45f, a), polar (pv, rad + 6, a) }, 1.8f);
    { juce::ColourGradient gl (juce::Colours::white.withAlpha (0.22f), f.getX(), f.getY(), juce::Colours::white.withAlpha (0.f), f.getX(), f.getCentreY(), false); g.setGradientFill (gl); g.fillRect (f.withHeight (f.getHeight() * 0.5f)); }
    g.restoreState();
    juce::ignoreUnused (lampInside);
}
inline void leds (G& g, RF r, float gr)
{
    g.setColour (C (0xff070708)); g.fillRoundedRectangle (r, 6); g.setColour (juce::Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (1), 6, 1.4f);
    g.setColour (text().withAlpha (0.85f)); g.setFont (font (12, true)); g.drawText ("GR", r.withWidth (40), juce::Justification::centred);
    const int N = 12; const float x0 = r.getX() + 42, w = (r.getRight() - 10 - x0) / (float) N; const int lit = gr < 0.15f ? 0 : juce::jlimit (1, N, (int) std::ceil (gr));   // 1 LED por dB
    for (int k = 0; k < N; ++k)
    {
        const C c = k < 5 ? C (0xff7ee03a) : k < 8 ? C (0xfff2d230) : k < 10 ? C (0xffff8a24) : C (0xffff3b30); const RF s (x0 + (float) k * w + 1.5f, r.getY() + 7, w - 3, r.getHeight() - 14);
        if (k < lit) { g.setColour (c.withAlpha (0.35f)); g.fillRoundedRectangle (s.expanded (2), 2); g.setColour (c); } else g.setColour (c.withAlpha (0.13f));
        g.fillRoundedRectangle (s, 1.5f);
    }
}
} // namespace qb

// perilla con estilo propio: 0 metal (falda negra moleteada) · 1 baquelita negra · 2 marfil moleteada con escala 0–10 · 3 aluminio grande
class QuadKnob : public juce::Slider
{
public:
    QuadKnob (int st, juce::Colour arcC) : style (st), arc (arcC)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (qb::A0, qb::A1, true); setMouseDragSensitivity (220); setVelocityBasedMode (false);
        textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
        setPopupDisplayEnabled (st == 0, true, nullptr);
    }
    void paint (juce::Graphics& g) override
    {
        using namespace qb; const auto b = getLocalBounds().toFloat(); const auto c = b.getCentre(); const float R = std::min (b.getWidth(), b.getHeight()) / 2;
        const float u = (float) valueToProportionOfLength (getValue()), av = A0 + (A1 - A0) * u; const bool en = isEnabled();
        // marcas
        const float tr = style == 2 ? R - 15 : R - 3;
        for (int k = 0; k <= (style == 2 ? 10 : 20); ++k) { const float a = A0 + (A1 - A0) * (float) k / (style == 2 ? 10.f : 20.f); g.setColour (juce::Colours::white.withAlpha (0.75f)); g.drawLine ({ polar (c, tr - (style == 2 ? 4 : 6), a), polar (c, tr, a) }, 1.4f); }
        if (style == 2) { g.setFont (font (12, true)); g.setColour (text()); for (int k = 0; k <= 10; ++k) { const auto t = polar (c, R - 6, A0 + (A1 - A0) * (float) k / 10.f); g.drawText (juce::String (k), RF (t.x - 9, t.y - 7, 18, 14), juce::Justification::centred); } }
        // arco de valor
        const float ar = style == 2 ? R - 22 : R - 12;
        if (u > 0.002f && style != 3) { juce::Path p; p.addCentredArc (c.x, c.y, ar, ar, 0, A0, av, true); ui::glowStroke (g, p, en ? arc : arc.withSaturation (0), 3.2f, 8); }
        const float rb = style == 2 ? R - 27 : style == 3 ? R - 10 : R - 17;
        { juce::Path sh; sh.addEllipse (c.x - rb, c.y - rb + 4, rb * 2, rb * 2); juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 14, {}).drawForPath (g, sh); }
        if (style == 0 || style == 3)
        {
            // falda negra moleteada
            g.setColour (C (0xff0c0c0d)); g.fillEllipse (c.x - rb, c.y - rb, rb * 2, rb * 2);
            g.setColour (juce::Colours::white.withAlpha (0.10f)); for (int k = 0; k < 48; ++k) { const float a = (float) k / 48.f * juce::MathConstants<float>::twoPi; g.drawLine ({ polar (c, rb - 1, a), polar (c, rb * 0.8f, a) }, 1.2f); }
            const float rc = style == 3 ? rb * 0.9f : rb * 0.74f;
            juce::ColourGradient m (C (0xfff4f4f5), c.x - rc * 0.5f, c.y - rc * 0.7f, C (0xff6c6e73), c.x + rc * 0.6f, c.y + rc, true); m.addColour (0.55, C (0xffb7b9bd)); g.setGradientFill (m); g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
            g.setColour (juce::Colours::black.withAlpha (0.08f)); for (float rr = rc * 0.15f; rr < rc; rr += 2.2f) g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.6f);
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1);
            g.setColour (juce::Colours::white); g.drawLine ({ polar (c, rc * (style == 3 ? 0.62f : 0.45f), av), polar (c, rc * 0.97f, av) }, style == 3 ? 4.f : 3.f);
            if (style == 3) { g.setFont (font (rc * 0.36f, true)); g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawText (pct(), RF (c.x - rc, c.y - rc * 0.24f + 1.5f, rc * 2, rc * 0.5f), juce::Justification::centred); g.setColour (juce::Colours::white); g.drawText (pct(), RF (c.x - rc, c.y - rc * 0.24f, rc * 2, rc * 0.5f), juce::Justification::centred); }
        }
        else if (style == 1)
        {
            // baquelita estriada sobre aro dorado
            g.setColour (C (0xff8a6a2e)); g.drawEllipse (c.x - rb - 3, c.y - rb - 3, rb * 2 + 6, rb * 2 + 6, 1.4f);
            juce::Path k; const int L = 9; for (int i = 0; i <= 180; ++i) { const float a = (float) i / 180.f * juce::MathConstants<float>::twoPi, rr = rb * (0.93f + 0.07f * std::cos ((float) L * a)); const auto p = polar (c, rr, a); i ? k.lineTo (p) : k.startNewSubPath (p); } k.closeSubPath();
            juce::ColourGradient bg (C (0xff4a4a4e), c.x - rb * 0.5f, c.y - rb * 0.7f, C (0xff050506), c.x + rb * 0.6f, c.y + rb, true); g.setGradientFill (bg); g.fillPath (k);
            g.setColour (juce::Colours::white.withAlpha (0.12f)); g.strokePath (k, juce::PathStrokeType (1));
            g.setColour (C (0xffe9d7b0)); g.drawLine ({ polar (c, rb * 0.72f, av), polar (c, rb * 0.95f, av) }, 3);
            g.setFont (font (rb * 0.42f, true)); g.setColour (juce::Colours::white); g.drawText (pct(), RF (c.x - rb, c.y - rb * 0.28f, rb * 2, rb * 0.56f), juce::Justification::centred);
        }
        else
        {
            // marfil moleteado con centro negro
            juce::Path k; const int T = 16; for (int i = 0; i <= 320; ++i) { const float a = (float) i / 320.f * juce::MathConstants<float>::twoPi, w = std::fmod (a * (float) T / juce::MathConstants<float>::twoPi, 1.f), rr = rb * (w < 0.55f ? 1.f : 0.91f); const auto p = polar (c, rr, a); i ? k.lineTo (p) : k.startNewSubPath (p); } k.closeSubPath();
            juce::ColourGradient ig (C (0xfffbf3df), c.x - rb * 0.4f, c.y - rb * 0.6f, C (0xffb9ab8b), c.x + rb * 0.6f, c.y + rb, true); g.setGradientFill (ig); g.fillPath (k);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.strokePath (k, juce::PathStrokeType (1));
            g.setColour (C (0xff1a1a1c)); g.drawLine ({ polar (c, rb * 0.62f, av), polar (c, rb * 0.98f, av) }, 3);
            const float ri = rb * 0.56f; juce::ColourGradient cg (C (0xff2a2a2d), c.x, c.y - ri, C (0xff050506), c.x, c.y + ri, false); g.setGradientFill (cg); g.fillEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2);
            g.setFont (font (ri * 0.62f, true)); g.setColour (juce::Colours::white); g.drawText (pct(), RF (c.x - ri, c.y - ri * 0.4f, ri * 2, ri * 0.8f), juce::Justification::centred);
        }
    }
    juce::String pct() const { return dbUnit ? "+" + juce::String (getValue(), 1) + " dB" : juce::String (juce::roundToInt (getValue())) + "%"; }
    bool dbUnit = false;
    int style; juce::Colour arc;
};

class QuadCard : public ModuleCard
{
public:
    QuadCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        const char* ids[5] = { "en", "wa", "bo", "pu", "cl" }; const int st[5] = { 0, 1, 0, 2, 3 };
        const juce::uint32 ac[5] = { 0xff2f7bff, 0xffe8c38a, 0xff7bd23a, 0xffe0302a, 0xffffffff };
        for (int i = 0; i < 5; ++i)
        {
            auto* k = knobs.add (new QuadKnob (st[i], juce::Colour (ac[i]))); addAndMakeVisible (k);
            atts.add (new SA (proc.apvts, pid (s.type, s.inst, ids[i]), *k));
            k->setDoubleClickReturnValue (true, i == 4 ? 100.0 : 0.0); k->onValueChange = [k] { k->repaint(); };
        }
        // DRIVE: cuánto se empuja la voz hacia los cuatro motores (el volumen se compensa solo)
        auto* d = new QuadKnob (0, juce::Colour (0xffe2b765)); d->dbUnit = true; knobs.add (d); addAndMakeVisible (d);
        atts.add (new SA (proc.apvts, pid (s.type, s.inst, "drive"), *d)); d->setDoubleClickReturnValue (true, 12.0);
        d->textFromValueFunction = [] (double v) { return "+" + juce::String (v, 1) + " dB"; };
        d->onValueChange = [this, d] { d->repaint(); repaint (driveText()); };
    }
    juce::Rectangle<float> panel (int e) const { const float pw = ((float) getWidth() - 38) / 2, ph = 124; return { 14 + (float) (e % 2) * (pw + 10), 102 + (float) (e / 2) * (ph + 8), pw, ph }; }
    void layout() override
    {
        for (int e = 0; e < 4; ++e) { const auto r = panel (e); const int d = e == 3 ? 120 : 106; knobs[e]->setBounds (juce::Rectangle<int> (d, d).withCentre ({ (int) (r.getRight() - (e == 3 ? 74 : 68)), (int) r.getCentreY() + (e == 3 ? 2 : 0) })); }
        knobs[4]->setBounds (juce::Rectangle<int> (94, 94).withCentre ({ getWidth() / 2 + 34, 406 }));
        knobs[5]->setBounds (juce::Rectangle<int> (84, 84).withCentre ({ getWidth() - 64, 406 }));
    }
    juce::Rectangle<int> driveText() const { return { getWidth() - 210, 384, 100, 46 }; }
    void tick() override
    {
        bool ch = false; for (int e = 0; e < 4; ++e) { const float rd = proc.grQuad[slot.inst][e].exchange (-1.f); if (rd >= 0) tgt[e] = rd; const float t = isOn() ? tgt[e] : 0.f; const float nv = needle[e] + (t - needle[e]) * (t > needle[e] ? 0.6f : 0.2f); if (std::abs (nv - needle[e]) > 0.01f) ch = true; needle[e] = nv; }
        if (ch) for (int e = 0; e < 4; ++e) repaint (panel (e).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        using namespace qb; ModuleCard::paint (g);
        const bool on = isOn();
        // ENERGY — aluminio con franja azul
        { const auto r = panel (0); juce::Path cl; cl.addRoundedRectangle (r, 10); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, cl);
          g.saveState(); g.reduceClipRegion (cl); brushed (g, r, C (0xffd9dadd), C (0xff8d9095), 11, 0.07f);
          const RF st (r.getX() + r.getWidth() * 0.14f, r.getY(), r.getWidth() * 0.22f, r.getHeight()); juce::ColourGradient bl (C (0xff1f56d6), st.getX(), 0, C (0xff0d3aa8), st.getRight(), 0, false); g.setGradientFill (bl); g.fillRect (st);
          grille (g, RF (st.getX() + 10, r.getBottom() - 34, st.getWidth() - 20, 22), 3, C (0xff9aa9d6)); g.restoreState();
          g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 10, 1); screws (g, r);
          vu (g, RF (r.getX() + 24, r.getY() + 18, 136, 74), C (0xfff0c272), needle[0], false); }
        // WARMTH — negro vintage con borde dorado
        { const auto r = panel (1); juce::Path cl; cl.addRoundedRectangle (r, 10); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, cl);
          g.saveState(); g.reduceClipRegion (cl); brushed (g, r, C (0xff1d1c1b), C (0xff0b0b0b), 23, 0.05f); g.restoreState();
          g.setColour (C (0xffb08a4a)); g.drawRoundedRectangle (r.reduced (1), 10, 2); g.setColour (C (0xff4a3a1c)); g.drawRoundedRectangle (r.reduced (4), 8, 1); screws (g, r);
          vu (g, RF (r.getX() + 26, r.getY() + 14, 140, 78), C (0xfff3c27a), needle[1], true);
          lamp (g, { r.getX() + 96, r.getBottom() - 17 }, 7, C (0xffff8a1a), on ? 0.75f + 0.25f * std::min (1.f, needle[1] / 4) : 0.f); }
        // BODY — verde grisáceo con medidor marfil y piloto rojo
        { const auto r = panel (2); juce::Path cl; cl.addRoundedRectangle (r, 10); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, cl);
          g.saveState(); g.reduceClipRegion (cl); brushed (g, r, C (0xff74826a), C (0xff4f5a49), 37, 0.06f);
          juce::Random rnd (5); for (int k = 0; k < 220; ++k) { g.setColour (juce::Colours::black.withAlpha (rnd.nextFloat() * 0.12f)); const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight(), w = 1 + rnd.nextFloat() * 3; g.fillEllipse (x, y, w, w); }
          g.restoreState(); g.setColour (C (0xff2d3329)); g.drawRoundedRectangle (r.reduced (0.5f), 10, 1.4f); screws (g, r);
          vu (g, RF (r.getX() + 24, r.getY() + 12, 136, 72), C (0xfff4ecd7), needle[2], false);
          grille (g, RF (r.getX() + 28, r.getBottom() - 26, 42, 13), 3, C (0xff5d6656)); grille (g, RF (r.getX() + 116, r.getBottom() - 26, 42, 13), 3, C (0xff5d6656));
          lamp (g, { r.getX() + 93, r.getBottom() - 19 }, 7, C (0xffff2a1f), on ? 0.35f + 0.65f * std::min (1.f, needle[2] / 3) : 0.f); }
        // PUNCH — negro mate con LEDs
        { const auto r = panel (3); juce::Path cl; cl.addRoundedRectangle (r, 10); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, cl);
          g.saveState(); g.reduceClipRegion (cl); brushed (g, r, C (0xff1a1a1c), C (0xff101012), 41, 0.04f); g.restoreState();
          g.setColour (C (0xffb9bcc2)); g.drawRoundedRectangle (r.reduced (1), 10, 1.6f); screws (g, r);
          leds (g, RF (r.getX() + 22, r.getY() + 18, 150, 30), needle[3]);
          grille (g, RF (r.getX() + 34, r.getY() + 60, 112, 44), 4); }
        // nombres de cada motor (pequeños, como serigrafía)
        { const char* nm[4] = { "ENERGY", "WARMTH", "BODY", "PUNCH" }; const juce::uint32 cc[4] = { 0xff2b2d33, 0xffd9b77a, 0xfff1ead6, 0xffd5d7dc };
          for (int e = 0; e < 4; ++e) { const auto r = panel (e); const auto k = knobs[e]->getBounds().toFloat(); spacedText (g, nm[e], RF (k.getX() - 10, r.getBottom() - 15, k.getWidth() + 20, 12), 9.5f, 2.f, C (cc[e]).withAlpha (0.85f), true); } }
        // CLEAN VOICE
        { const float y = 360; const auto k = knobs[4]->getBounds().toFloat();
          g.setColour (text()); g.setFont (font (21, true)); g.drawText ("CLEAN", RF (k.getX() - 150, y + 6, 130, 22), juce::Justification::centredRight); g.drawText ("VOICE", RF (k.getX() - 150, y + 28, 130, 22), juce::Justification::centredRight);
          g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) y + 55, k.getX() - 112, k.getX() - 20);
          spacedText (g, "DRY SIGNAL", RF (k.getX() - 150, y + 60, 130, 14), 10.f, 2.4f, ui::dim()); 
          auto wave = [&] (float x0, float x1, int seed) { juce::Random rnd (seed); const float cy = 406; for (float x = x0; x < x1; x += 5) { const float e = std::sin ((x - x0) / (x1 - x0) * juce::MathConstants<float>::pi), h = (6 + rnd.nextFloat() * 30) * e; g.setColour (juce::Colours::white.withAlpha (0.12f + 0.22f * e)); g.fillRoundedRectangle (x, cy - h / 2, 1.6f, h, 0.8f); } };
          wave (24, k.getX() - 160, 3);
          const auto dt = driveText().toFloat(); g.setColour (text()); g.setFont (font (17, true)); g.drawText ("DRIVE", dt.withHeight (22), juce::Justification::centredRight);
          g.setColour (C (0xffe2b765)); g.setFont (font (13, true)); g.drawText ("+" + juce::String (knobs[5]->getValue(), 1) + " dB", dt.withTrimmedTop (24), juce::Justification::centredRight); }
    }
private:
    float needle[4] {}, tgt[4] {};
};

// perilla negra moleteada con puntero blanco (HARMONICS)
class HxKnob : public juce::Slider
{
public:
    HxKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true); setMouseDragSensitivity (240); setVelocityBasedMode (false);
    }
    void paint (juce::Graphics& g) override
    {
        using C = juce::Colour; const auto b = getLocalBounds().toFloat(); const auto c = b.getCentre(); const float R = std::min (b.getWidth(), b.getHeight()) / 2 - 2;
        const float A0 = juce::MathConstants<float>::pi * 1.25f, A1 = juce::MathConstants<float>::pi * 2.75f, av = A0 + (A1 - A0) * (float) valueToProportionOfLength (getValue());
        auto pol = [&] (float r, float a) { return juce::Point<float> (c.x + r * std::sin (a), c.y - r * std::cos (a)); };
        { juce::Path sh; sh.addEllipse (c.x - R, c.y - R + 4, R * 2, R * 2); juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 12, {}).drawForPath (g, sh); }
        // falda moleteada
        juce::Path k; const int T = 24; for (int i = 0; i <= 480; ++i) { const float a = (float) i / 480.f * juce::MathConstants<float>::twoPi, w = std::fmod (a * (float) T / juce::MathConstants<float>::twoPi, 1.f), rr = R * (w < 0.5f ? 1.f : 0.93f); const auto p = pol (rr, a); i ? k.lineTo (p) : k.startNewSubPath (p); } k.closeSubPath();
        juce::ColourGradient sg (C (0xff4a4b4f), c.x - R * 0.5f, c.y - R * 0.7f, C (0xff050506), c.x + R * 0.6f, c.y + R, true); g.setGradientFill (sg); g.fillPath (k);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.strokePath (k, juce::PathStrokeType (0.8f));
        // tapa
        const float rc = R * 0.66f; juce::ColourGradient cg (C (0xff3c3d41), c.x - rc * 0.4f, c.y - rc * 0.6f, C (0xff0b0b0c), c.x + rc * 0.5f, c.y + rc, true); g.setGradientFill (cg); g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
        g.setColour (juce::Colours::white.withAlpha (0.16f)); g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1);
        g.setColour (juce::Colours::white); g.drawLine ({ pol (rc * 0.2f, av), pol (R * 0.97f, av) }, 2.6f);
    }
};

class ExciterCard : public ModuleCard
{
public:
    ExciterCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        const char* ids[3] = { "int", "output", "mix" }; const double def[3] = { 5.0, 0.0, 50.0 };
        for (int i = 0; i < 3; ++i)
        {
            auto* k = new HxKnob(); knobs.add (k); addAndMakeVisible (k);
            atts.add (new SA (proc.apvts, pid (s.type, s.inst, ids[i]), *k));
            k->setDoubleClickReturnValue (true, def[i]); k->onValueChange = [this] { repaint(); };
            k->setPopupDisplayEnabled (true, true, nullptr);
        }
        freqP = proc.param (s.type, s.inst, "freq");
        knobs[0]->textFromValueFunction = [] (double v) { return juce::String (v, 1); };
        knobs[1]->textFromValueFunction = [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; };
        knobs[2]->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + "%"; };
    }
    juce::Rectangle<float> plate() const { return { 14, 102, (float) getWidth() - 28, (float) getHeight() - 112 }; }
    juce::Rectangle<float> meterArea() const { const auto p = plate(); return { p.getX() + 18, p.getY() + 16, p.getWidth() - 36, 66 }; }
    juce::Rectangle<float> lightsArea() const { const auto p = plate(); return { p.getX(), p.getY() + 92, p.getWidth(), 22 }; }
    void layout() override
    {
        const int cx = getWidth() / 2;
        knobs[0]->setBounds (juce::Rectangle<int> (58, 58).withCentre ({ cx - 54, 282 }));   // INTENSITY
        knobs[2]->setBounds (juce::Rectangle<int> (58, 58).withCentre ({ cx + 54, 282 }));   // MIX
        knobs[1]->setBounds (juce::Rectangle<int> (56, 56).withCentre ({ cx, 410 }));        // OUTPUT
    }
    // FREQ: los tres pilotos son botones (3k presencia · 5k claridad · 10k aire)
    juce::Rectangle<float> freqBtn (int k) const { const auto la = lightsArea(); const float w = 44, gap = 8, x0 = la.getCentreX() - (3 * w + 2 * gap) / 2; return { x0 + (float) k * (w + gap), la.getY(), w, la.getHeight() }; }
    int freqSel() const { return juce::roundToInt (freqP->convertFrom0to1 (freqP->getValue())); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int k = 0; k < 3; ++k) if (freqBtn (k).contains (e.position)) { freqP->beginChangeGesture(); freqP->setValueNotifyingHost (freqP->convertTo0to1 ((float) k)); freqP->endChangeGesture(); repaint(); return; }
        ModuleCard::mouseUp (e);
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        for (int k = 0; k < 3; ++k) if (freqBtn (k).contains (e.position)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); return; }
        ModuleCard::mouseMove (e);
    }
    void tick() override
    {
        if (freqSel() != shownF) { shownF = freqSel(); repaint (lightsArea().toNearestInt().expanded (20)); }
        const float d = isOn() ? proc.hxDrive[slot.inst].load() : 0.f, in = isOn() ? proc.hxIn[slot.inst].load() : 0.f;
        const float nv = lvl + (d - lvl) * (d > lvl ? 0.5f : 0.2f); sig = in > 0.003f;
        if (std::abs (nv - lvl) > 0.01f || sig != lastSig) { lvl = nv; lastSig = sig; repaint (meterArea().getUnion (lightsArea()).toNearestInt().expanded (6)); }
    }
    void paint (juce::Graphics& g) override
    {
        using C = juce::Colour; ModuleCard::paint (g);
        const auto p = plate(); const float cx = p.getCentreX();
        // placa de aluminio cepillado con tornillos y filete negro
        { juce::Path pl; pl.addRoundedRectangle (p, 10); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, { 0, 4 }).drawForPath (g, pl);
          g.saveState(); g.reduceClipRegion (pl); qb::brushed (g, p, C (0xffd5d7da), C (0xff8f9297), 77, 0.08f); g.restoreState();
          g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawRoundedRectangle (p.reduced (0.5f), 10, 1);
          g.setColour (C (0xff1b1c1f).withAlpha (0.8f)); g.drawRoundedRectangle (p.reduced (8), 6, 1.6f);
          for (auto q : { p.getTopLeft() + juce::Point<float> (14, 14), p.getTopRight() + juce::Point<float> (-14, 14), p.getBottomLeft() + juce::Point<float> (14, -14), p.getBottomRight() + juce::Point<float> (-14, -14) }) qb::screw (g, q, 5); }
        // medidor: cuánto «aprieta» la saturación (0–6 dB), barra verde → ámbar → roja con aguja
        { const auto m = meterArea(); g.setColour (C (0xff111214)); g.fillRoundedRectangle (m.expanded (4), 6);
          juce::ColourGradient fg (C (0xfff7efd9), m.getCentreX(), m.getY(), C (0xffd8ccae), m.getCentreX(), m.getBottom(), false); g.setGradientFill (fg); g.fillRoundedRectangle (m, 3);
          const auto bar = juce::Rectangle<float> (m.getX() + 12, m.getCentreY() - 2, m.getWidth() - 24, 9);
          juce::ColourGradient bg (C (0xff5fbf3a), bar.getX(), 0, C (0xffe94b2c), bar.getRight(), 0, false); bg.addColour (0.55, C (0xffe9d43a)); bg.addColour (0.75, C (0xfff09a2c)); g.setGradientFill (bg); g.fillRect (bar);
          g.setColour (C (0xff2a2418)); g.setFont (font (9, true));
          for (int k = 0; k <= 6; ++k) { const float x = bar.getX() + bar.getWidth() * (float) k / 6.f; g.drawLine (x, bar.getY() - 6, x, bar.getY() - 1, 1); g.drawText (juce::String (k), juce::Rectangle<float> (x - 8, m.getY() + 4, 16, 10), juce::Justification::centred); }
          g.drawText ("dB", juce::Rectangle<float> (m.getRight() - 28, m.getBottom() - 16, 24, 12), juce::Justification::centredRight);
          const float u = juce::jlimit (0.f, 1.f, lvl / 6.f), nx = bar.getX() + bar.getWidth() * u;
          g.setColour (C (0xff111111)); g.drawLine (nx, m.getY() + 14, nx, bar.getBottom() + 10, 1.8f);
          { juce::ColourGradient gl (juce::Colours::white.withAlpha (0.25f), m.getX(), m.getY(), juce::Colours::white.withAlpha (0.f), m.getX(), m.getCentreY(), false); g.setGradientFill (gl); g.fillRect (m.withHeight (m.getHeight() * 0.45f)); }
          g.setColour (C (0xff1b1c1f)); for (int k = -1; k <= 1; k += 2) { juce::Path t; const float y = k < 0 ? m.getY() - 1 : m.getBottom() + 1; t.addTriangle (m.getCentreX() - 4, y - 4.f * (float) k, m.getCentreX() + 4, y - 4.f * (float) k, m.getCentreX(), y); g.fillPath (t); } }
        // botones de frecuencia iluminados (blanco 3k · rojo 5k · verde 10k)
        { const bool on = isOn(); const int sel = freqSel(); const C cols[3] = { C (0xfff4f4f0), C (0xffff3b2a), C (0xff3ee05a) }; const char* txt[3] = { "3k", "5k", "10k" };
          for (int k = 0; k < 3; ++k)
          {
            const auto r = freqBtn (k); const bool lit = k == sel, glow = lit && on;
            g.setColour (C (0xff0d0d0e)); g.fillRoundedRectangle (r.expanded (2), 3);
            if (glow) { juce::ColourGradient halo (cols[k].withAlpha (0.45f), r.getCentreX(), r.getCentreY(), cols[k].withAlpha (0.f), r.getCentreX() + 34, r.getCentreY(), true); g.setGradientFill (halo); g.fillEllipse (r.expanded (16)); }
            juce::ColourGradient lg (lit ? cols[k].brighter (on ? 0.5f : -0.6f) : cols[k].darker (2.4f), r.getX(), r.getY(), lit ? (on ? cols[k] : cols[k].darker (1.2f)) : cols[k].darker (3.2f), r.getX(), r.getBottom(), false); g.setGradientFill (lg); g.fillRoundedRectangle (r, 2);
            g.setColour (juce::Colours::white.withAlpha (lit ? 0.45f : 0.1f)); g.fillRoundedRectangle (r.reduced (3).withHeight (4), 1);
            g.setColour (lit ? C (0xff151515) : cols[k].withAlpha (0.55f)); g.setFont (font (12, true)); g.drawText (txt[k], r.translated (0, 1), juce::Justification::centred);
          } }
        // escalas impresas
        auto scale = [&] (juce::Slider* kn, const std::vector<std::pair<double, juce::String>>& marks, float rad)
        {
            const auto c = kn->getBounds().toFloat().getCentre(); const float A0 = juce::MathConstants<float>::pi * 1.25f, A1 = juce::MathConstants<float>::pi * 2.75f;
            for (auto& [v, t] : marks)
            {
                const float a = A0 + (A1 - A0) * (float) kn->valueToProportionOfLength (v), sx = std::sin (a), sy = -std::cos (a);
                g.setColour (C (0xff1d1e21)); g.drawLine (c.x + (rad - 13) * sx, c.y + (rad - 13) * sy, c.x + (rad - 7) * sx, c.y + (rad - 7) * sy, 1.3f);
                g.setFont (font (10.5f, true)); g.drawText (t, juce::Rectangle<float> (c.x + rad * sx - 13, c.y + rad * sy - 7, 26, 14), juce::Justification::centred);
            }
        };
        scale (knobs[0], { { 0, "0" }, { 2, "2" }, { 4, "4" }, { 5, "5" }, { 6, "6" }, { 8, "8" }, { 10, "10" } }, 41);
        scale (knobs[2], { { 0, "0" }, { 25, "" }, { 50, "50" }, { 75, "" }, { 100, "100" } }, 41);
        scale (knobs[1], { { -12, "-12" }, { -6, "-6" }, { 0, "0" }, { 6, "6" }, { 12, "12" } }, 42);
        { const float xs[2] = { cx - 54, cx + 54 }; const char* nm[2] = { "INTENSITY", "MIX" };
          for (int k = 0; k < 2; ++k) { spacedText (g, nm[k], { xs[k] - 54, 326, 108, 16 }, 11.5f, 2.f, C (0xff1d1e21), true);
            g.setColour (C (0xff3a3326)); g.setFont (font (12, true)); g.drawText (k ? juce::String (juce::roundToInt (knobs[2]->getValue())) + "%" : juce::String (knobs[0]->getValue(), 1), juce::Rectangle<float> (xs[k] - 54, 342, 108, 14), juce::Justification::centred); } }
        g.setColour (C (0xff1d1e21).withAlpha (0.7f)); g.setFont (font (9, true)); g.drawText ("FOCUS", juce::Rectangle<float> (p.getX(), lightsArea().getBottom() + 1, p.getWidth(), 11), juce::Justification::centred);
        spacedText (g, "OUTPUT", { p.getX(), 452, p.getWidth(), 16 }, 12.5f, 2.4f, C (0xff1d1e21), true);
        { const double o = knobs[1]->getValue(); g.setColour (C (0xff3a3326)); g.setFont (font (12, true)); g.drawText ((o > 0.05 ? "+" : "") + juce::String (o, 1) + " dB", juce::Rectangle<float> (p.getX(), 468, p.getWidth(), 14), juce::Justification::centred); }
    }
private:
    float lvl = 0; bool sig = false, lastSig = false; juce::RangedAudioParameter* freqP = nullptr; int shownF = -1;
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
        case Type::Quad: return std::make_unique<QuadCard> (p, s, pos);
        default: return nullptr;
    }
}

} // namespace ui
