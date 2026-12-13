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

// botones rápidos de la cabecera de cada módulo: duplicar · eliminar
class IconButton : public juce::Button
{
public:
    explicit IconButton (int k) : juce::Button (k ? "del" : "dup"), kind (k) { setTooltip (k ? "Delete" : "Duplicate"); }
    void paintButton (juce::Graphics& g, bool hl, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1); const auto acc = kind ? juce::Colour (0xffff5a5a) : ui::text();
        if (hl) { g.setColour (acc.withAlpha (down ? 0.28f : 0.16f)); g.fillRoundedRectangle (r, 7); }
        g.setColour (hl ? (kind ? acc : juce::Colours::white) : ui::text().withAlpha (0.62f)); const auto c = r.getCentre();
        if (kind)   // papelera
        {
            g.drawLine (c.x - 7, c.y - 5, c.x + 7, c.y - 5, 1.6f); g.drawLine (c.x - 2.5f, c.y - 7.5f, c.x + 2.5f, c.y - 7.5f, 1.6f);
            juce::Path b; b.startNewSubPath (c.x - 5.5f, c.y - 3.5f); b.lineTo (c.x - 4.5f, c.y + 7.5f); b.lineTo (c.x + 4.5f, c.y + 7.5f); b.lineTo (c.x + 5.5f, c.y - 3.5f);
            g.strokePath (b, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.drawLine (c.x - 1.6f, c.y - 1, c.x - 1.3f, c.y + 5, 1.2f); g.drawLine (c.x + 1.6f, c.y - 1, c.x + 1.3f, c.y + 5, 1.2f);
        }
        else        // dos hojas superpuestas
        {
            g.drawRoundedRectangle (c.x - 7, c.y - 7, 10, 11, 2, 1.5f);
            g.setColour (hl ? juce::Colour (0xff2a2d33) : juce::Colour (0xff1c1e23)); g.fillRoundedRectangle (c.x - 3, c.y - 3, 10, 11, 2);
            g.setColour (hl ? juce::Colours::white : ui::text().withAlpha (0.62f)); g.drawRoundedRectangle (c.x - 3, c.y - 3, 10, 11, 2, 1.5f);
            g.drawLine (c.x + 2, c.y - 0.5f, c.x + 2, c.y + 5.5f, 1.3f); g.drawLine (c.x - 1, c.y + 2.5f, c.x + 5, c.y + 2.5f, 1.3f);
        }
    }
    int kind;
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
// quien aloja ventanas a pantalla completa (RackRoot): las tarjetas lo buscan entre sus padres
struct OverlayHost { virtual ~OverlayHost() = default; virtual void openSweetEQ (int inst) = 0; virtual void openAdvanced (rack::Type t, int inst) = 0; };
// botón «AVANZADO» de las tarjetas (abre la ventana grande con todos los controles)
class AdvButton : public juce::Button
{
public:
    explicit AdvButton (juce::Colour c) : juce::Button ("adv"), col (c) { setTooltip (juce::String::fromUTF8 ("Advanced controls")); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool hl, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1); g.setColour (col.withAlpha (down ? 0.36f : hl ? 0.26f : 0.14f)); g.fillRoundedRectangle (r, 7);
        const auto c = hl ? juce::Colours::white : col.brighter (0.35f); const float x0 = r.getX() + 6, x1 = r.getRight() - 6;
        const float ys[3] = { r.getY() + 8.5f, r.getCentreY(), r.getBottom() - 8.5f }, ks[3] = { 0.68f, 0.3f, 0.55f };   // icono de faders: tres líneas con su perilla
        for (int i = 0; i < 3; ++i) { g.setColour (c.withAlpha (0.55f)); g.drawLine (x0, ys[i], x1, ys[i], 1.4f); const float kx = x0 + (x1 - x0) * ks[i]; g.setColour (c); g.fillEllipse (kx - 2.8f, ys[i] - 2.8f, 5.6f, 5.6f); }
    }
    juce::Colour col;
};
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
        if (I.type != Type::Input && I.type != Type::Output)
        {
            addAndMakeVisible (delB); delB.onClick = [this] { if (onAction) onAction (position, "del"); };
            if (! I.unique) { addAndMakeVisible (dupB); dupB.onClick = [this] { if (onAction) onAction (position, "dup"); }; }
        }
        if (! I.unique && juce::String (I.params.back().id) == "out")
        {
            addAndMakeVisible (outF); outF.getProperties().set ("big", true); outF.setColour (juce::Slider::trackColourId, col); outF.setSliderStyle (juce::Slider::LinearHorizontal); outF.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            outAtt = std::make_unique<SA> (proc.apvts, pid (s.type, s.inst, "out"), outF); { auto* qo = proc.param (s.type, s.inst, "out"); outF.setDoubleClickReturnValue (true, qo->convertFrom0to1 (qo->getDefaultValue())); } outF.onValueChange = [this] { repaint (outArea()); };
        }
        if (I.type == Type::Triple || I.type == Type::Echo || I.type == Type::Delay || I.type == Type::Dual || I.type == Type::Silk)
        { advB = std::make_unique<AdvButton> (col); addAndMakeVisible (*advB); advB->onClick = [this] { if (auto* h = findParentComponentOfClass<OverlayHost>()) h->openAdvanced (slot.type, slot.inst); }; }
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
        { spacedText (g, I.name, r.withHeight (30).withTrimmedLeft (I.type == Type::Input ? -40 : 30).withTrimmedRight (I.type == Type::Input ? 60 : 66).toFloat(), I.type == Type::Input ? 18 : 14, 1.f, ui::text()); }
        else
        {
            ui::skinTitle (g, I.name, r.withY (r.getY() + 34).withHeight (32).toFloat(), juce::jmin (25.f, (float) getWidth() * 0.105f));
            if (*I.sub) spacedText (g, I.sub, r.withY (r.getY() + 66).withHeight (18).toFloat(), 13.f, 2.4f, ui::text().withAlpha (0.6f));
            if (! I.unique) { g.setColour (ui::dim()); g.setFont (font (11)); if (instCount > 1) g.drawText (juce::String (slot.inst + 1), r.withHeight (30).withTrimmedLeft (34).withRight (dupB.getX() - 4), juce::Justification::centredRight); }
        }
    }
    juce::Rectangle<int> outArea() const { return { 10, getHeight() - 48, getWidth() - 20, 40 }; }
    void resized() override { power.setBounds (12, 12, 30, 30); dots.setBounds (getWidth() - 46, 12, 34, 30);
        delB.setBounds (getWidth() - 76, 13, 28, 28); dupB.setBounds (getWidth() - 104, 13, 28, 28); if (outAtt) outF.setBounds (outArea().withHeight (28).reduced (4, 0)); if (advB) advB->setBounds (advBounds()); layout(); }
    virtual juce::Rectangle<int> advBounds() const { return { getWidth() - (I.unique ? 104 : 132), 13, 28, 28 }; }
    void paintOverChildren (juce::Graphics& g) override
    {
        paintStickers (g);
        if (! outAtt) return; const auto a = outArea();
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawHorizontalLine (a.getY() - 3, (float) a.getX() + 8, (float) a.getRight() - 8);
        const auto lab = a.withTrimmedTop (26).withHeight (12).reduced (12, 0);   // etiqueta debajo del fader, en letra más pequeña
        spacedText (g, "OUT GAIN", lab.toFloat(), 9.5f, 1.6f, ui::text().withAlpha (0.7f));
        const double v = std::abs (outF.getValue()) < 0.005 ? 0.0 : outF.getValue(); g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (10.f));
        g.drawText ((v > 0 ? "+" : "") + juce::String (v, 1) + " dB", lab, juce::Justification::centredRight);
    }
    virtual void layout() {}
    // stickers del skin: solo decoración, en huecos libres de cada módulo (no tapan controles ni reciben clics)
    std::vector<juce::Rectangle<float>> stickerSlots() const
    {
        const float w = (float) getWidth();
        switch (I.type)
        {
            case Type::Input:    return { { w - 58, 280, 52, 52 }, { w - 58, 394, 52, 52 } };
            case Type::Preamp:   return { { 2, 82, 42, 42 } };
            case Type::PitchFix: return { { w - 76, 46, 50, 50 } };
            case Type::Dual:     return { { 8, 286, 56, 56 }, { w - 64, 286, 56, 56 } };
            case Type::Silk:     return { { w - 58, 158, 52, 52 } };
            case Type::Quad:     return { { 10, 332, 132, 100 }, { w - 182, 26, 64, 64 } };
            case Type::Triple:   return { { 12, 50, 42, 42 } };
            case Type::Echo: case Type::Delay: return { { w - 64, 44, 54, 54 } };
            case Type::Sweet:    return { { w - 66, 222, 56, 56 } };
            case Type::Output:   return { { w - 62, 334, 48, 48 } };
            case Type::HardTune: return { { w - 76, 46, 50, 50 } };
            case Type::Doubler:  return { { 10, 228, 48, 48 } };
            case Type::SweetAir: return { { 10, 300, 44, 44 } };
            case Type::Smooth:   return { { w - 60, 46, 44, 44 } };
            case Type::Glass:    return { { 12, 46, 44, 44 } };
            case Type::Smack:    return { { 12, 300, 40, 40 } };
            default:             return {};
        }
    }
    std::vector<const char*> stickerNames (int sk) const
    {
        using V = std::vector<const char*>;
        switch (I.type)
        {
            case Type::Input:    return sk == 1 ? V { "panda", "shibasun" } : sk == 2 ? V { "fire", "smiley" } : V { "skulls", "helmet" };
            case Type::Preamp:   return sk == 1 ? V { "cat" } : sk == 2 ? V { "star" } : V { "helmet" };
            case Type::PitchFix: return sk == 1 ? V { "bunny" } : sk == 2 ? V { "cassette" } : V { "skulls" };
            case Type::Dual:     return sk == 1 ? V { "cat", "shibasun" } : sk == 2 ? V { "skull", "bolt" } : V { "skulls", "helmet" };
            case Type::Silk:     return sk == 1 ? V { "maneki" } : sk == 2 ? V { "bolt2" } : V { "skulls" };
            case Type::Quad:     return sk == 1 ? V { "graycat", "maneki" } : sk == 2 ? V { "skullhp", "skullcrown" } : V { "helmet", "skulls" };
            case Type::Triple:   return sk == 1 ? V { "bunny" } : sk == 2 ? V { "star" } : V { "skulls" };
            case Type::Echo: case Type::Delay: return sk == 1 ? V { "panda" } : sk == 2 ? V { "crown" } : V { "helmet" };
            case Type::Sweet:    return sk == 1 ? V { "redpanda" } : sk == 2 ? V { "tiger" } : V { "panther" };
            case Type::Output:   return sk == 1 ? V { "cat" } : sk == 2 ? V { "bolt" } : V { "skulls" };
            case Type::HardTune: return sk == 1 ? V { "bunny" } : sk == 2 ? V { "skullhp" } : V { "helmet" };
            case Type::Doubler:  return sk == 1 ? V { "panda" } : sk == 2 ? V { "cassette" } : V { "skulls" };
            case Type::SweetAir: return sk == 1 ? V { "bunny" } : sk == 2 ? V { "star" } : V { "helmet" };
            case Type::Smooth:   return sk == 1 ? V { "graycat" } : sk == 2 ? V { "bolt2" } : V { "skulls" };
            case Type::Glass:    return sk == 1 ? V { "maneki" } : sk == 2 ? V { "star" } : V { "helmet" };
            case Type::Smack:    return sk == 1 ? V { "bunny" } : sk == 2 ? V { "skulls" } : V { "bolt2" };
            default:             return {};
        }
    }
    void paintStickers (juce::Graphics& g)
    {
        const int sk = ui::uiSkin(); if (sk < 1 || sk > 3) return;
        const auto slots = stickerSlots(); const auto names = stickerNames (sk);
        for (size_t i = 0; i < slots.size() && i < names.size(); ++i)
        {
            const auto im = ui::sticker (sk, names[i]); if (! im.isValid()) continue;
            const auto box = slots[i]; const float sc = juce::jmin (box.getWidth() / (float) im.getWidth(), box.getHeight() / (float) im.getHeight());
            const float dw = (float) im.getWidth() * sc, dh = (float) im.getHeight() * sc;
            const juce::Rectangle<float> d (box.getCentreX() - dw / 2, box.getBottom() - dh, dw, dh);
            // sombra suave + sticker
            g.setColour (juce::Colours::black.withAlpha (0.4f)); g.drawImage (im, d.translated (2, 3), juce::RectanglePlacement::stretchToFit, true);
            g.setOpacity (1.f); g.drawImage (im, d, juce::RectanglePlacement::stretchToFit, false);
        }
    }
    // arriba (nombre): arrastrar para reordenar · resto de la tarjeta sin controles: la mano desplaza el rack
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStartOk = e.y < 90 && I.type != Type::Input && I.type != Type::Output; panning = ! dragStartOk; if (onSelect) onSelect (*this);
        if (panning) { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { panView = v->getViewPositionX(); panX = e.getScreenX(); } }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStartOk && e.getDistanceFromDragStart() > 6 && onDragStart) { dragStartOk = false; onDragStart (*this, e); return; }
        if (panning) if (auto* v = findParentComponentOfClass<juce::Viewport>()) { const float sc = juce::Component::getApproximateScaleFactorForComponent (this); v->setViewPosition (panView - juce::roundToInt ((float) (e.getScreenX() - panX) / juce::jmax (0.1f, sc)), 0); }
    }
    void mouseUp (const juce::MouseEvent&) override { panning = false; }
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (e.y < 90 && I.type != Type::Input && I.type != Type::Output ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor); }
    bool dragHot = false, selected = false; int instCount = 1; std::function<void (ModuleCard&)> onSelect;

protected:
    void showMenu()
    {
        juce::PopupMenu m;
        if (I.type != Type::Input)
        {
            m.addItem (1, isOn() ? "Disable" : "Enable");
            if (! I.unique) m.addItem (2, "Duplicate");
            m.addItem (4, "Reset values");
            if (I.type != Type::Output) { m.addSeparator(); m.addItem (3, "Delete"); }
        }
        else m.addItem (4, "Reset values");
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
    PowerButton power; DotsButton dots; IconButton dupB { 0 }, delB { 1 }; std::unique_ptr<BA> powerAtt; bool dragStartOk = false, panning = false; int panView = 0, panX = 0; juce::Slider outF; std::unique_ptr<SA> outAtt;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<SA> atts; std::unique_ptr<juce::Button> advB;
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
        knobs[0]->setBounds (14, 42, 104, 104);
        lcB.setBounds (16, 270, 24, 24); hcB.setBounds (16, 384, 24, 24);
        knobs[1]->setBounds (18, 298, 64, 64); knobs[2]->setBounds (18, 412, 64, 64);
    }
    juce::Rectangle<float> curveArea() const { return { 14, 182, (float) getWidth() - 28, 70 }; }
    // botones de pendiente: 6 · 12 · 24 dB/oct
    juce::Rectangle<float> slopeBtn (int which, int k) const { const float y = which ? 452.f : 338.f, w = 30; return { 88 + (float) k * (w + 4), y, w, 18 }; }
    int slopeOf (int which) const { auto* q = which ? hcSl : lcSl; return juce::roundToInt (q->convertFrom0to1 (q->getValue())); }
    void tick() override
    {
        const int a = slopeOf (0), b = slopeOf (1); if (a != sA || b != sB) { sA = a; sB = b; repaint(); }
        // medidor: pico exacto (se retiene 2 s), RMS de 300 ms y aviso de saturación que queda encendido hasta hacer clic
        const auto now = juce::Time::getMillisecondCounter();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float pk = (ch ? proc.inPkR : proc.inPkL).exchange (0.f);
            bar[ch] = std::max (pk, bar[ch] * 0.86f);
            if (pk >= hold[ch] || now - holdT[ch] > 2000) { hold[ch] = pk; holdT[ch] = now; }
            if (pk >= 0.989f) clip = true;
        }
        repaint (meterArea().toNearestInt().expanded (4));
    }
    juce::Rectangle<float> meterArea() const { return { 124, 30, (float) getWidth() - 136, 146 }; }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (meterArea().contains (e.position)) { clip = false; hold[0] = hold[1] = 0; repaint(); return; }
        for (int w = 0; w < 2; ++w) for (int k = 0; k < 3; ++k) if (slopeBtn (w, k).contains (e.position))
        { auto* q = w ? hcSl : lcSl; q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) k)); q->endChangeGesture(); repaint(); return; }
        ModuleCard::mouseUp (e);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 14, 148, 104, 20 }, 15);
        paintMeter (g);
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
    void paintMeter (juce::Graphics& g)
    {
        const auto m = meterArea(); const float top = m.getY() + 14, bot = m.getBottom() - 34, bw = 8;
        auto y = [&] (float db) { return bot - (bot - top) * juce::jlimit (0.f, 1.f, (db + 48) / 48); };
        auto dbOf = [] (float v) { return juce::Decibels::gainToDecibels (v, -100.f); };
        auto fmt = [] (float db) { return db <= -99.f ? juce::String ("-inf") : (db > 0 ? "+" : "") + juce::String (db, 1); };
        // aviso de saturación (clic en el medidor para borrarlo)
        g.setColour (clip ? juce::Colour (0xffff3b3b) : juce::Colour (0xff2a1416)); g.fillRoundedRectangle (m.getX() + 2, m.getY() + 2, bw * 2 + 4, 7, 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = m.getX() + 2 + ch * (bw + 4); g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (x, top - 2, bw, bot - top + 4, 2);
            const float db = dbOf (bar[ch]);
            for (float s0 = -48; s0 < db && s0 < 0; s0 += 2)
            {
                const auto c = s0 >= -4 ? juce::Colour (0xffff4d4d) : s0 >= -12 ? juce::Colour (0xffffc04d) : col;
                g.setColour (c); g.fillRect (x + 1.5f, y (s0 + 2) + 0.8f, bw - 3, y (s0) - y (s0 + 2) - 1.2f);
            }
            const float hy = y (dbOf (hold[ch])); if (hold[ch] > 0.004f) { g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRect (x + 1, hy - 1, bw - 2, 2.f); }
        }
        g.setFont (font (8.5f)); 
        for (int d : { 0, -6, -12, -18, -24, -36, -48 })
        {
            const float yy = y ((float) d); g.setColour (d == -18 ? col : ui::dim()); g.drawHorizontalLine ((int) yy, m.getX() + 2 * bw + 8, m.getX() + 2 * bw + 12);
            g.drawText (juce::String (d), juce::Rectangle<float> (m.getX() + 2 * bw + 13, yy - 5, 22, 10), juce::Justification::centredLeft);
        }
        // lectura exacta
        const float tx = m.getX() + 2 * bw + 36, tw = m.getRight() - tx;
        const float pk = dbOf (std::max (hold[0], hold[1])), rm = dbOf (std::max (proc.inRmsL.load(), proc.inRmsR.load()));
        g.setColour (ui::dim()); g.setFont (font (9, true)); g.drawText ("PEAK", juce::Rectangle<float> (tx, top - 4, tw, 11), juce::Justification::centredLeft);
        g.setColour (pk > -0.1f ? juce::Colour (0xffff4d4d) : pk > -6 ? juce::Colour (0xffffc04d) : ui::text()); g.setFont (font (15, true)); g.drawText (fmt (pk), juce::Rectangle<float> (tx, top + 7, tw, 18), juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (font (9, true)); g.drawText ("RMS", juce::Rectangle<float> (tx, top + 34, tw, 11), juce::Justification::centredLeft);
        g.setColour (ui::text()); g.setFont (font (15, true)); g.drawText (fmt (rm), juce::Rectangle<float> (tx, top + 45, tw, 18), juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (font (8.5f)); g.drawText ("dBFS", juce::Rectangle<float> (tx, top + 66, tw, 10), juce::Justification::centredLeft);
        g.setColour (ui::dim().withAlpha (0.8f)); g.setFont (font (8.5f)); g.drawText ("L   R", juce::Rectangle<float> (m.getX() + 1, bot + 4, 2 * bw + 6, 10), juce::Justification::centred);
        g.drawText ("LEVEL", juce::Rectangle<float> (m.getX(), bot + 18, m.getWidth(), 12), juce::Justification::centred);
    }
    PowerButton lcB, hcB; std::unique_ptr<BA> bAtt[2]; juce::RangedAudioParameter *lcSl = nullptr, *hcSl = nullptr; int sA = -1, sB = -1;
    float bar[2] {}, hold[2] {}; juce::uint32 holdT[2] {}; bool clip = false;
};

// ---------------------------------------------------------------- OUTPUT
class OutputCard : public ModuleCard
{
public:
    // GAIN → CLIPPER (SOFT / HARD / LIMIT + CEILING) → medidores: lo que sale del rack nunca pasa del techo
    OutputCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos), clipB (col)
    {
        knob (knobs, atts, "gain", col, dbFmt);
        knob (knobs, atts, "ceil", col, [] (double v) { return juce::String (v, 1) + " dB"; }, false);
        knobs[1]->onValueChange = [this] { repaint(); }; knobs[0]->onValueChange = [this] { repaint(); };
        knobs[0]->setTooltip (juce::String::fromUTF8 ("GAIN: final level, after the clipper (it doesn't move the red line or change how much is clipped). The final output is shown bottom right"));
        knobs[1]->setTooltip (juce::String::fromUTF8 ("CEILING: the clipper cuts above this (before GAIN)"));
        addAndMakeVisible (clipB); clipAtt = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "clip"), clipB); clipB.onStateChange = [this] { repaint(); };
        clipB.setTooltip (juce::String::fromUTF8 ("CLIPPER at the very end: raise GAIN and the ceiling is never exceeded"));
        const char* nm[3] = { "SOFT", "HARD", "LIMIT" };
        for (int m = 0; m < 3; ++m)
        {
            auto& b = modeB[m]; b.setButtonText (nm[m]); b.setClickingTogglesState (false); addAndMakeVisible (b);
            b.setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.3f)); b.setColour (juce::TextButton::textColourOnId, col); b.getProperties().set ("col", (juce::int64) col.getARGB());
            b.onClick = [this, m] { if (auto* q = proc.param (slot.type, slot.inst, "cmode")) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) m)); q->endChangeGesture(); } };
        }
        modeB[0].setTooltip (juce::String::fromUTF8 ("Soft clip: rounds the peaks (warmer)"));
        modeB[1].setTooltip (juce::String::fromUTF8 ("Hard clip: maximum loudness, snare attack intact"));
        modeB[2].setTooltip (juce::String::fromUTF8 ("Zero-latency limiter + safety clip (more transparent)"));
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 62, 44, 124, 124);
        clipB.setBounds (16, 206, 24, 24);
        const int bw = (getWidth() - 32 - 8) / 3; for (int m = 0; m < 3; ++m) modeB[m].setBounds (16 + m * (bw + 4), 236, bw, 24);
        knobs[1]->setBounds (getWidth() - 58, 266, 40, 40);
    }
    void tick() override
    {
        const float a = proc.clipL.load(), b = proc.clipR.load(); ml = std::max (a, ml * 0.85f); mr = std::max (b, mr * 0.85f);   // las barras = lo que entra al OUTPUT (antes del GAIN), con o sin clipper · la salida final va en SALIDA
        const float o = std::max (proc.outL.load(), proc.outR.load()); outPk = o > outPk ? o : outPk * 0.95f;
        const float gq = proc.outGR.exchange (0.f); gr = gq > gr ? gq : gr * 0.88f;
        const int md = juce::roundToInt (proc.param (slot.type, slot.inst, "cmode")->convertFrom0to1 (proc.param (slot.type, slot.inst, "cmode")->getValue()));
        for (int m = 0; m < 3; ++m) { modeB[m].setToggleState (m == md, juce::dontSendNotification); modeB[m].setAlpha (clipB.getToggleState() ? 1.f : 0.45f); }
        knobs[1]->setAlpha (clipB.getToggleState() ? 1.f : 0.45f);
        repaint (meterArea().expanded (4, 30)); repaint (0, 200, getWidth(), 110);
    }
    juce::Rectangle<int> meterArea() const { return { 30, 326, getWidth() - 50, getHeight() - 362 }; }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 0, 168, getWidth(), 20 }, 15);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (196, 20, (float) getWidth() - 20);
        const bool on = clipB.getToggleState();
        g.setColour (on ? col : ui::dim()); g.setFont (font (12.5f, true)); g.drawText ("CLIPPER", 46, 206, 90, 24, juce::Justification::centredLeft);
        g.setColour (on && gr > 0.05f ? juce::Colour (0xffff6b6b) : ui::dim()); g.setFont (font (11.5f)); g.drawText (on ? "-" + juce::String (gr, 1) + " dB" : juce::String ("OFF"), getWidth() - 86, 206, 70, 24, juce::Justification::centredRight);
        { const juce::Rectangle<float> bar (16, 268, (float) getWidth() - 86, 6); g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (bar, 3);
          if (on) { g.setColour (juce::Colour (0xffff6b6b)); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.f, 1.f, gr / 24.f)), 3); } }
        g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText ("CEILING", 16, 280, 80, 14, juce::Justification::centredLeft);
        g.setColour (on ? col.brighter (0.3f) : ui::dim()); g.setFont (font (11.5f)); g.drawText (knobs[1]->getTextFromValue (knobs[1]->getValue()), 16, 293, 90, 14, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine (314, 20, (float) getWidth() - 20);
        const auto m = meterArea(); const int bw = 14, x0 = m.getX() + 8;
        auto db2y = [&] (float db) { return (float) m.getBottom() - (float) m.getHeight() * juce::jlimit (0.f, 1.f, (db + 60) / 60); };
        for (int ch = 0; ch < 2; ++ch)
        {
            const int x = x0 + ch * 26; g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle ((float) x, (float) m.getY(), (float) bw, (float) m.getHeight(), 3);
            const float db = juce::Decibels::gainToDecibels (ch ? mr : ml, -60.f);
            for (float s = -60; s < db; s += 2.5f) { const auto c = s > -6 ? juce::Colour (0xffe2d4ff) : s > -18 ? juce::Colour (0xffb79cff) : juce::Colour (0xff8a63f0); g.setColour (c); g.fillRect ((float) x + 2, db2y (s + 2.5f) + 1, (float) bw - 4, db2y (s) - db2y (s + 2.5f) - 1.5f); }
            label (g, ch ? "R" : "L", { x - 4, m.getBottom() + 4, bw + 8, 18 }, 13);
        }
        {   // línea del techo: se arrastra con el ratón (arriba/abajo) hasta −60 dB
            const float cy = db2y ((float) knobs[1]->getValue()); const auto lc = juce::Colour (0xffff6b6b).withAlpha (on ? 0.95f : 0.35f);
            g.setColour (lc); g.fillRect ((float) x0 - 6, cy - (dragCeil ? 1.25f : 0.75f), 52.f, dragCeil ? 2.5f : 1.5f);
            juce::Path tri; tri.addTriangle ((float) x0 - 12, cy - 5, (float) x0 - 12, cy + 5, (float) x0 - 5, cy); g.fillPath (tri);
        }
        // el medidor muestra lo que entra al GAIN (mismo punto que la línea roja); la salida final, en número
        g.setColour (ui::dim()); g.setFont (font (9.5f)); g.drawText ("OUTPUT", getWidth() - 70, m.getBottom() - 28, 60, 12, juce::Justification::centredRight);
        g.setColour (ui::dim()); g.setFont (font (9.5f)); g.drawText ("INPUT", m.getX() - 4, m.getY() - 15, 60, 12, juce::Justification::centredLeft);
        g.setColour (ui::text().withAlpha (0.9f)); g.setFont (font (11.5f)); g.drawText (juce::String (juce::Decibels::gainToDecibels (outPk, -60.f), 1) + " dB", getWidth() - 74, m.getBottom() - 15, 64, 14, juce::Justification::centredRight);
        g.setFont (font (11)); g.setColour (ui::dim());
        for (int d : { 0, -6, -12, -18, -24, -36, -48, -60 }) { const float y = db2y ((float) d); g.drawHorizontalLine ((int) y, (float) x0 + 60, (float) x0 + 68); g.drawText (juce::String (d), x0 + 72, (int) y - 7, 40, 14, juce::Justification::centredLeft); }
    }
    // arrastrar en el medidor = mover el CEILING (si el clipper estaba apagado, se enciende)
    bool overMeter (juce::Point<int> p) const { return meterArea().expanded (14, 8).withWidth (70).contains (p); }
    void setCeilFromY (int y)
    {
        const auto m = meterArea(); const float db = juce::jlimit (-60.f, 0.f, -60.f + 60.f * (float) (m.getBottom() - y) / (float) m.getHeight());   // la línea es el CEILING: independiente del GAIN
        if (auto* q = proc.param (slot.type, slot.inst, "ceil")) q->setValueNotifyingHost (q->convertTo0to1 (db));
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! overMeter (e.getPosition())) { ModuleCard::mouseDown (e); return; }
        dragCeil = true; if (! clipB.getToggleState()) clipB.setToggleState (true, juce::sendNotification);
        if (auto* q = proc.param (slot.type, slot.inst, "ceil")) q->beginChangeGesture(); setCeilFromY (e.y); repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragCeil) { setCeilFromY (e.y); repaint(); } else ModuleCard::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (dragCeil) { dragCeil = false; if (auto* q = proc.param (slot.type, slot.inst, "ceil")) q->endChangeGesture(); repaint(); } else ModuleCard::mouseUp (e); }
    void mouseMove (const juce::MouseEvent& e) override { if (overMeter (e.getPosition())) setMouseCursor (juce::MouseCursor::UpDownResizeCursor); else ModuleCard::mouseMove (e); }
    float ml = 0, mr = 0, gr = 0, outPk = 0; bool dragCeil = false;
private:
    PowerButton clipB; std::unique_ptr<BA> clipAtt; juce::TextButton modeB[3];
};

// ---------------------------------------------------------------- SWEET TRICK
class SweetCard : public ModuleCard
{
public:
    // MIX (truco Pultec) grande · LOW CUT / HIGH CUT propios a los lados · gráfica: clic → EQ paramétrico completo
    SweetCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos), lcB (col), hcB (col)
    {
        knob (knobs, atts, "amt", col, pctFmt);
        knob (knobs, atts, "lc", col, [] (double v) { return hzFmt (v); }, false); knob (knobs, atts, "hc", col, [] (double v) { return hzFmt (v); }, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        addAndMakeVisible (lcB); addAndMakeVisible (hcB); lcB.onStateChange = hcB.onStateChange = [this] { repaint(); };
        bAtt[0] = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "lcOn"), lcB); bAtt[1] = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "hcOn"), hcB);
    }
    // lo que cambia la gráfica: cortes del INPUT + parámetros del EQ de esta instancia (punteros fijos, barato por tick)
    void tick() override
    {
        if (watch.empty()) { for (const char* id : { "lcOn", "lc", "lcSl", "hcOn", "hc", "hcSl" }) watch.push_back (proc.param (Type::Input, 0, id));
                             for (size_t k = 2; k + 1 < I.params.size(); ++k) watch.push_back (proc.param (slot.type, slot.inst, I.params[k].id)); last.assign (watch.size(), -1.f); }
        bool ch = false; for (size_t k = 0; k < watch.size(); ++k) { const float v = watch[k] ? watch[k]->getValue() : 0.f; if (v != last[k]) { last[k] = v; ch = true; } }
        if (ch) repaint();
    }
    std::vector<juce::RangedAudioParameter*> watch; std::vector<float> last;
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 74, 104, 148, 148);
        knobs[1]->setBounds (14, 132, 50, 50); knobs[2]->setBounds (getWidth() - 64, 132, 50, 50);
        lcB.setBounds (26, 104, 24, 24); hcB.setBounds (getWidth() - 52, 104, 24, 24);
    }
    juce::Rectangle<float> graphArea() const { return { 14, (float) getHeight() - 214, (float) getWidth() - 28, 146 }; }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "MIX", { 0, 258, getWidth(), 22 }, 17);
        for (int k = 1; k < 3; ++k) { const auto kb = knobs[k]->getBounds(); const bool on = (k == 1 ? lcB : hcB).getToggleState();
            label (g, k == 1 ? "LOW CUT" : "HIGH CUT", { kb.getX() - 14, kb.getBottom() + 1, kb.getWidth() + 28, 13 }, 10);
            label (g, on ? knobs[k]->getTextFromValue (knobs[k]->getValue()) : juce::String ("OFF"), { kb.getX() - 14, kb.getBottom() + 14, kb.getWidth() + 28, 13 }, 10.5f, col.brighter (0.3f)); }
        // curva de respuesta real: Pultec + LOW/HIGH CUT + bandas del EQ + cortes del módulo INPUT
        const auto r = graphArea(); g.setColour (juce::Colour (0xff08090b).withAlpha (0.55f)); g.fillRoundedRectangle (r, 8);
        g.setColour (juce::Colours::white.withAlpha (hoverGraph ? 0.25f : 0.08f)); g.drawRoundedRectangle (r, 8, 1);
        auto S = proc.sweetSettings (slot.inst); if (! isOn()) { S = {}; S.amt = 0; }
        const double fsd = 48000; const auto cuts = inputCutCoefs (proc, fsd); const int nc = (int) cuts.size();
        auto xOf = [&] (double f) { return r.getX() + 6 + (r.getWidth() - 12) * (float) (std::log (f / 20) / std::log (1000.0)); };
        auto yOf = [&] (double db) { return juce::jlimit (r.getY() + 4, r.getBottom() - 4, r.getCentreY() - (float) db / 15 * r.getHeight() * 0.45f); };
        juce::Path p; for (int i = 0; i <= 160; ++i) { const double f = 20 * std::pow (1000.0, i / 160.0); double db = dn::SweetTrick::totalDb (S, f); for (int k = 0; k < nc; ++k) db += dn::biquadMagDb (cuts[(size_t) k], f, fsd);
            const float x = xOf (f), y = yOf (db); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
        glowStroke (g, p, col, 2.2f, 14);
        for (int k = 0; k < 6; ++k) if (S.b[(size_t) k].on) { const auto& b = S.b[(size_t) k]; const float x = xOf (b.f), y = yOf (b.type == 3 ? 0.0 : b.g); g.setColour (col.brighter (0.4f)); g.fillEllipse (x - 3.5f, y - 3.5f, 7, 7); }
        g.setColour (ui::text().withAlpha (hoverGraph ? 0.9f : 0.45f)); g.setFont (font (9.5f)); g.drawText (juce::String::fromUTF8 ("EQ ▸"), r.reduced (8, 5), juce::Justification::topRight);
    }
    void mouseMove (const juce::MouseEvent& e) override { const bool h = graphArea().contains (e.position); if (h != hoverGraph) { hoverGraph = h; repaint (graphArea().expanded (2).toNearestInt()); } if (h) setMouseCursor (juce::MouseCursor::PointingHandCursor); else ModuleCard::mouseMove (e); }
    void mouseExit (const juce::MouseEvent&) override { if (hoverGraph) { hoverGraph = false; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        ModuleCard::mouseUp (e);
        if (graphArea().contains (e.mouseDownPosition) && e.getDistanceFromDragStart() < 5) if (auto* h = findParentComponentOfClass<OverlayHost>()) h->openSweetEQ (slot.inst);
    }
private:
    PowerButton lcB, hcB; std::unique_ptr<BA> bAtt[2]; bool hoverGraph = false;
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
        ModuleCard::paint (g); label (g, "MIX", { 0, 280, getWidth(), 24 }, 17);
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
        const char* nm[2] = { "DYNAMIC", "MUTE S" };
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
        if (! mute()) knobs[0]->setBounds (getWidth() / 2 - 84, 138, 140, 140);
        else { knobs[0]->setBounds (10, 152, 88, 88); knobs[1]->setBounds (106, 152, 88, 88); }   // deja sitio al medidor DS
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
        const float g = proc.grSilk[slot.inst].exchange (0.f); gr = g > gr ? g : std::max (g, gr - 0.5f);
        if (gr >= pk) { pk = gr; pkHold = 45; } else if (pkHold > 0) --pkHold; else pk = std::max (gr, pk - 0.4f);   // pico retenido 1,5 s para poder leerlo
        repaint (specArea().expanded (4, 30).toNearestInt()); repaint (meterArea().expanded (40, 24).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        if (! mute()) label (g, "DE-ESS", { getWidth() / 2 - 84, 280, 140, 24 }, 17);
        else { label (g, "SENSITIVITY", { knobs[0]->getX() - 6, 254, knobs[0]->getWidth() + 12, 20 }, 12.f); label (g, "MIX S", { knobs[1]->getX(), 254, knobs[1]->getWidth(), 20 }, 12.5f);
               g.setColour (ui::dim()); g.setFont (font (10.5f)); g.drawText (juce::String::fromUTF8 ("0% = S muted"), juce::Rectangle<int> (knobs[1]->getX() - 10, 274, knobs[1]->getWidth() + 20, 16), juce::Justification::centred); }
        {   // medidor DS: cuánto baja DE VERDAD la S (agudos que entran contra los que salen), escala lineal cada 3 dB + número con pico retenido
            const auto mr = meterArea(); g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (mr, 5);
            auto yv = [&] (float db) { return mr.getY() + mr.getHeight() * juce::jlimit (0.f, 1.f, db / 15.f); };
            if (gr > 0.05f) { g.setColour (juce::Colour (0xffec4899)); g.fillRoundedRectangle (mr.withHeight (yv (gr) - mr.getY()).reduced (1.5f, 1), 3.5f); }
            if (pk > 0.3f) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (mr.getX() + 1, yv (pk) - 1, mr.getWidth() - 2, 2.f); }
            g.setFont (font (9)); 
            for (int d : { 0, 3, 6, 9, 12, 15 }) { g.setColour (ui::dim()); g.drawText (d ? "-" + juce::String (d) : juce::String ("0"), juce::Rectangle<float> (mr.getX() - 26, yv ((float) d) - 6, 22, 12), juce::Justification::centredRight);
                                                   g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (mr.getX(), yv ((float) d) - 0.5f, mr.getWidth(), 1.f); }
            g.setColour (ui::dim()); g.setFont (font (10, true)); g.drawText ("DS", juce::Rectangle<float> (mr.getX() - 6, mr.getY() - 16, 22, 12), juce::Justification::centred);
            g.setColour (pk > 0.3f ? juce::Colour (0xffec4899) : ui::text().withAlpha (0.6f)); g.setFont (font (13, true));
            g.drawText (pk > 0.05f ? "-" + juce::String (pk, 1) : juce::String ("0.0"), juce::Rectangle<float> (mr.getRight() - 46, mr.getBottom() + 4, 46, 16), juce::Justification::centredRight);
        }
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
        const auto tag = juce::Rectangle<float> (xs - (mute() ? 36 : 52), r.getY() + 4, mute() ? 72.f : 104.f, 20).constrainedWithin (r); g.setColour (juce::Colour (0xff141518)); g.fillRoundedRectangle (tag, 5); g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (tag, 5, 1);
        g.setColour (ui::text()); g.setFont (font (12.5f, true)); g.drawText ((mute() ? juce::String() : juce::String ("FOCUS ")) + hzFmt (fsel), tag, juce::Justification::centred);
        if (listening) { g.setColour (ui::text()); g.setFont (font (11)); g.drawText (juce::String::fromUTF8 ("🎧 listening to the band"), r.withTrimmedTop (r.getHeight() - 36).withHeight (16), juce::Justification::centred); }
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
    std::array<float, 2048> ring {}; int rp = 0; std::array<float, 1024> spec {}; float gr = 0, pk = 0; int pkHold = 0; bool listening = false;
    juce::Rectangle<float> meterArea() const { return { (float) getWidth() - 30, 156, 10, 122 }; }
};

// ---------------------------------------------------------------- TRIPLE SPACE
class TripleCard : public ModuleCard
{
public:
    // DECAY grande al centro · abajo PRE-DELAY / MIX / TONE · LOW CUT y HIGH CUT arriba a los lados · DUCK y RELEASE debajo de ellos
    TripleCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "dec", col, [] (double v) { return juce::String (3.0 * v, 1) + " s"; });
        knob (knobs, atts, "pre", col, [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; }, false);
        knob (knobs, atts, "amt", col, pctFmt, false);
        knob (knobs, atts, "tone", col, [] (double v) { return std::abs (v) < 3 ? juce::String ("Neutral") : (v < 0 ? juce::String::fromUTF8 ("Warm ") : "Bright ") + juce::String (juce::roundToInt (std::abs (v))); }, false, true);
        knob (knobs, atts, "lc", col, [] (double v) { return v <= 20.5 ? juce::String ("OFF") : hzFmt (v); }, false); knob (knobs, atts, "hc", col, [] (double v) { return v >= 19900 ? juce::String ("OFF") : hzFmt (v); }, false);
        knob (knobs, atts, "duck", col, [] (double v) { return v < 0.5 ? juce::String ("OFF") : juce::String (juce::roundToInt (v)) + "%"; }, false);
        knob (knobs, atts, "drel", col, [] (double v) { return v < 1000 ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v / 1000.0, 2) + " s"; }, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[6]->setTooltip (juce::String::fromUTF8 ("DUCK: lowers the reverb while you sing and brings it back in the gaps (wet signal only)"));
        knobs[7]->setTooltip (juce::String::fromUTF8 ("RELEASE: how smoothly the reverb comes back after the phrase"));
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 78, 108, 156, 156);
        knobs[4]->setBounds (14, 106, 50, 50); knobs[5]->setBounds (getWidth() - 64, 106, 50, 50);
        knobs[6]->setBounds (14, 200, 50, 50); knobs[7]->setBounds (getWidth() - 64, 200, 50, 50);
        const int w = getWidth() / 3; for (int i = 0; i < 3; ++i) knobs[i + 1]->setBounds (i * w + w / 2 - 34, 324, 68, 68);
    }
    void tick() override { const float d = proc.duckGR[slot.inst].load(); if (std::abs (d - shownDuck) > 0.2f) { shownDuck = d; repaint (0, 190, 80, 110); } }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "DECAY", { 0, 278, getWidth(), 24 }, 17);
        const char* sn[4] = { "LOW CUT", "HIGH CUT", "DUCK", "RELEASE" };
        for (int k = 4; k < 8; ++k) { const auto kb = knobs[k]->getBounds(); label (g, sn[k - 4], { kb.getX() - 14, kb.getBottom() + 1, kb.getWidth() + 28, 13 }, 10);
            label (g, knobs[k]->getTextFromValue (knobs[k]->getValue()), { kb.getX() - 14, kb.getBottom() + 14, kb.getWidth() + 28, 13 }, 10.5f, col.brighter (0.3f)); }
        if (shownDuck > 0.3f)   // cuánto está bajando la reverb ahora
        { const auto kb = knobs[6]->getBounds(); const float f = juce::jlimit (0.f, 1.f, shownDuck / 20.f); g.setColour (col.withAlpha (0.85f)); g.fillRoundedRectangle ((float) kb.getRight() + 1, (float) kb.getY() + 4 + (1 - f) * 0, 3.f, (float) (kb.getHeight() - 8) * f, 1.5f); }
        const int w = getWidth() / 3; const char* nm[3] = { "PRE-DELAY", "MIX", "TONE" };
        for (int i = 0; i < 3; ++i)
        {
            label (g, nm[i], { i * w, 394, w, 18 }, 12.5f);
            const auto box = juce::Rectangle<float> ((float) (i * w + 6), 414, (float) w - 12, 24); g.setColour (juce::Colour (0xff0b0c0f)); g.fillRoundedRectangle (box, 5);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (box, 5, 1); label (g, knobs[i + 1]->getTextFromValue (knobs[i + 1]->getValue()), box.toNearestInt(), 12.5f);
        }
    }
private:
    float shownDuck = 0;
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


// ---------------------------------------------------------------- DIMENSION X (Triple H-Delay)
class DelayCard : public ModuleCard
{
public:
    DelayCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        static const char* mixId[3] = { "a_mx", "b_mx", "c_mx" };
        static const char* divId[3] = { "a_dL", "b_dL", "c_dL" };
        static const char* onId[3]  = { "a_on", "b_on", "c_on" };
        for (int u = 0; u < 3; ++u)
        {
            knob (knobs, atts, mixId[u], unitCol (u), pctFmt);
            auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c);
            c->addItemList (echoTimes (10), 1);
            cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, divId[u]), *c));
            uPw[u] = std::make_unique<PowerButton> (unitCol (u));
            addAndMakeVisible (*uPw[u]);
            uPwAtt[u] = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, onId[u]), *uPw[u]);
            uPw[u]->onStateChange = [this] { repaint(); };
        }
        openB.setButtonText ("OPEN DIMENSION X");
        openB.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1a3b78));
        openB.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        openB.getProperties().set ("col", (juce::int64) 0xff2b6de0);
        openB.onClick = [this] { if (auto* h = findParentComponentOfClass<OverlayHost>()) h->openAdvanced (slot.type, slot.inst); };
        addAndMakeVisible (openB);

        tap.setButtonText ("TAP TEMPO"); addAndMakeVisible (tap);
        tap.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5b528));
        tap.setColour (juce::TextButton::buttonColourId, juce::Colour (0xfff5b528).withAlpha (0.10f));
        tap.getProperties().set ("col", (juce::int64) 0xfff5b528);
        tap.onClick = [this] { tapNow(); };

        sync.setButtonText ("HOST"); sync.setClickingTogglesState (false); addAndMakeVisible (sync);
        sync.setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.30f));
        sync.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        sync.onClick = [this]
        {
            const bool toBpm = isHostMode();
            static const char* tbIds[3] = { "a_tb", "b_tb", "c_tb" };
            for (const char* id : tbIds)
                if (auto* q = proc.param (slot.type, slot.inst, id))
                {
                    q->beginChangeGesture();
                    q->setValueNotifyingHost (q->convertTo0to1 (toBpm ? 1.f : 0.f));
                    q->endChangeGesture();
                }
            refreshSyncBtn();
        };
        refreshSyncBtn();

        knobs[0]->setTooltip ("SLAPBACK (Blue): dry/wet level");
        knobs[1]->setTooltip ("STEREO (Purple): dry/wet level");
        knobs[2]->setTooltip ("LONG (Gold): dry/wet level");
        tap.setTooltip ("TAP: tap the beat (HOST snaps note division, BPM sets manual tempo)");
        sync.setTooltip ("Switch between DAW tempo (HOST) and manual tempo (BPM)");
    }
    void layout() override
    {
        const int w = (getWidth() - 20) / 3;
        for (int i = 0; i < 3; ++i)
        {
            const int x0 = 10 + i * w;
            uPw[i]->setBounds (x0 + w / 2 - 10, 107, 20, 20);
            knobs[i]->setBounds (x0 + w / 2 - 47, 130, 94, 94);
            combos[i]->setBounds (x0 + 6, 266, w - 12, 28);
        }
        openB.setBounds (20, 314, getWidth() - 40, 34);
        tap.setBounds (20, 396, 126, 36);
        sync.setBounds (getWidth() - 78, 401, 58, 26);
    }
    int activeTabIdx() const
    {
        if (auto* q = proc.param (slot.type, slot.inst, "tab"))
            return juce::jlimit (0, 2, juce::roundToInt (q->convertFrom0to1 (q->getValue())));
        return 0;
    }
    bool isHostMode() const
    {
        static const char* tbIds[3] = { "a_tb", "b_tb", "c_tb" };
        if (auto* q = proc.param (slot.type, slot.inst, tbIds[activeTabIdx()]))
            return juce::roundToInt (q->convertFrom0to1 (q->getValue())) != 1;
        return true;
    }
    void refreshSyncBtn()
    {
        const bool host = isHostMode();
        sync.setToggleState (host, juce::dontSendNotification);
        sync.setButtonText (host ? "HOST" : "BPM");
        repaint (150, 390, getWidth() - 160, 50);
    }
    double bpm() const
    {
        return isHostMode() ? proc.hostBpm.load()
             : (double) proc.param (slot.type, slot.inst, "bpm")->convertFrom0to1 (proc.param (slot.type, slot.inst, "bpm")->getValue());
    }
    void tick() override
    {
        const bool host = isHostMode();
        if (host != lastHost) { lastHost = host; refreshSyncBtn(); }
        if (std::abs (bpm() - shown) > 0.05) { shown = bpm(); repaint (150, 390, 160, 50); }
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        const int w = (getWidth() - 20) / 3;
        static const char* nm[3]     = { "SLAPBACK", "STEREO", "LONG" };
        static const char* mdId[3]   = { "a_mode", "b_mode", "c_mode" };
        static const char* modeNm[3] = { "STEREO", "PING PONG", "DUAL L/R" };
        // 3 barritas de color icónicas (azul · morado · oro) debajo de TRIPLE DELAY
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (unitCol (i).withAlpha (uPw[i]->getToggleState() ? 0.92f : 0.25f));
            g.fillRoundedRectangle ((float) (10 + i * w + 14), 100.f, (float) (w - 28), 3.f, 1.5f);
        }
        for (int i = 0; i < 3; ++i)
        {
            const bool uOn = uPw[i]->getToggleState();
            const int md = juce::jlimit (0, 2, (int) std::lround (proc.param (slot.type, slot.inst, mdId[i])->convertFrom0to1 (proc.param (slot.type, slot.inst, mdId[i])->getValue())));
            const juce::Rectangle<int> r (10 + i * w, 227, w, 19);
            g.setColour (uOn ? unitCol (i) : ui::dim().withAlpha (0.45f));
            g.setFont (font (12.5f, true)); g.drawText (nm[i], r, juce::Justification::centred);
            g.setColour (uOn ? ui::text().withAlpha (0.65f) : ui::dim().withAlpha (0.35f));
            g.setFont (font (9.5f, true)); g.drawText (modeNm[md], r.translated (0, 16), juce::Justification::centred);
        }
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawHorizontalLine (304, 20, (float) getWidth() - 20);
        g.drawHorizontalLine (362, 20, (float) getWidth() - 20);
        g.drawVerticalLine (156, 398, 432);
        // Ducking resumen
        const bool dkOn = proc.param (slot.type, slot.inst, "dkOn")->getValue() > 0.5f;
        const int dkPct = juce::roundToInt (proc.param (slot.type, slot.inst, "dk")->convertFrom0to1 (proc.param (slot.type, slot.inst, "dk")->getValue()));
        const bool ser  = proc.param (slot.type, slot.inst, "ser")->getValue() > 0.5f;
        g.setColour (ui::dim()); g.setFont (font (10.5f, true));
        g.drawText (juce::String (ser ? "SERIAL" : "PARALLEL") + juce::String::fromUTF8 ("  ·  DUCK ") + (dkOn ? juce::String (dkPct) + "%" : "OFF"),
                    20, 368, getWidth() - 40, 18, juce::Justification::centred);
        g.setColour (ui::text()); g.setFont (font (24, true));
        g.drawText (juce::String (shown, 1), 166, 396, 86, 36, juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (font (11.5f, true));
        g.drawText ("BPM", 244, 401, 36, 26, juce::Justification::centredLeft);
        g.setColour (ui::dim().withAlpha (0.75f)); g.setFont (font (10.f));
        g.drawText (juce::String::fromUTF8 ("3x H-Delay Stereo · Blur · Auto Pan"), 20, 436, getWidth() - 40, 14, juce::Justification::centred);
    }
private:
    static juce::Colour unitCol (int u)
    { static const juce::uint32 c[3] = { 0xff2aa8f5, 0xff9b5cf6, 0xfff5b528 }; return juce::Colour (c[u]); }
    void tapNow()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! taps.empty() && now - taps.back() > 2600.0) taps.clear();
        taps.push_back (now); if (taps.size() > 6) taps.erase (taps.begin());
        if (taps.size() < 2) return;
        const double dtSec = (taps.back() - taps[taps.size() - 2]) * 0.001;
        if (isHostMode())
        {
            // HOST: cuantiza la división de la unidad activa al tempo del DAW (1 a 1 H-Delay)
            const double curBpm = proc.hostBpm.load();
            int bestDiv = 0; double bestErr = 1e9;
            const auto& D = ac::divs();
            for (int k = 0; k < (int) D.size(); ++k)
            {
                const double sec = ac::divSeconds (k, curBpm);
                const double err = std::abs (std::log (std::max (1e-4, sec) / std::max (1e-4, dtSec)));
                if (err < bestErr) { bestErr = err; bestDiv = k; }
            }
            static const char* divIds[3] = { "a_dL", "b_dL", "c_dL" };
            if (auto* q = proc.param (slot.type, slot.inst, divIds[activeTabIdx()]))
            {
                q->beginChangeGesture();
                q->setValueNotifyingHost (q->convertTo0to1 ((float) bestDiv));
                q->endChangeGesture();
            }
        }
        else
        {
            double sum = 0; for (size_t i = 1; i < taps.size(); ++i) sum += taps[i] - taps[i - 1];
            const double bpmv = ac::tapToBpm (sum / (double) (taps.size() - 1) * 0.001);
            if (auto* b = proc.param (slot.type, slot.inst, "bpm"))
            {
                b->beginChangeGesture();
                b->setValueNotifyingHost (b->convertTo0to1 ((float) bpmv));
                b->endChangeGesture();
            }
        }
    }
    std::unique_ptr<PowerButton> uPw[3]; std::unique_ptr<BA> uPwAtt[3];
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt;
    juce::TextButton openB, tap, sync;
    std::vector<double> taps; double shown = 0; bool lastHost = true;
};


// ---------------------------------------------------------------- SWEET AIR
class SweetAirCard : public ModuleCard
{
public:
    // AIR y PRESENCE grandes · MIX abajo · la curva muestra qué zona se abre y cuánto está levantando cada banda ahora
    SweetAirCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "air", col, pctFmt); knob (knobs, atts, "pres", juce::Colour (0xffc8b6ff), pctFmt); knob (knobs, atts, "mix", col, pctFmt);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[0]->setTooltip (juce::String::fromUTF8 ("AIR: silky shine above 9 kHz. Lifts soft detail, not harsh S's"));
        knobs[1]->setTooltip (juce::String::fromUTF8 ("PRESENCE: clarity around 3 kHz without getting harsh"));
        knobs[2]->setTooltip (juce::String::fromUTF8 ("MIX: how much of the parallel enhancement is added to the voice"));
    }
    void layout() override
    {
        const int w = getWidth() / 2, big = juce::jmin (112, w - 24);
        knobs[0]->setBounds (w / 2 - big / 2 + 4, 108, big, big); knobs[1]->setBounds (w + w / 2 - big / 2 - 4, 108, big, big);
        knobs[2]->setBounds (getWidth() / 2 - 36, 252, 72, 72);
    }
    void tick() override
    {
        const float a = proc.saAir[slot.inst].exchange (0), b = proc.saPres[slot.inst].exchange (0);
        ba = a > ba ? a : std::max (a, ba - 0.25f); bp = b > bp ? b : std::max (b, bp - 0.25f); repaint (graphArea().expanded (4).toNearestInt());
    }
    juce::Rectangle<float> graphArea() const { return { 14, 352, (float) getWidth() - 28, (float) getHeight() - 412 }; }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        const int w = getWidth() / 2;
        label (g, "AIR", { 0, knobs[0]->getBottom() + 2, w, 20 }, 15); label (g, "PRESENCE", { w, knobs[1]->getBottom() + 2, w, 20 }, 15);
        label (g, "MIX", { 0, knobs[2]->getBottom() - 2, getWidth(), 18 }, 13);
        const auto r = graphArea(); if (r.getHeight() < 30) return;
        g.setColour (juce::Colour (0xff08090b).withAlpha (0.55f)); g.fillRoundedRectangle (r, 8); g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r, 8, 1);
        // curva: realce máximo posible (tenue) y realce de ahora (con brillo)
        const double fs = 48000; const auto bpC = dn::makeBiquad (dn::BqType::BandPass, 3200, fs, 0.8, 0); const auto hpC = dn::makeBiquad (dn::BqType::HighPass, 9000, fs, 0.6, 0);
        auto val = [&] (const char* id) { auto* q = proc.param (slot.type, slot.inst, id); return q->convertFrom0to1 (q->getValue()) / 100.0; };
        const double m = isOn() ? val ("mix") : 0.0, kA = val ("air") * 1.8 * m, kP = val ("pres") * 1.2 * m;
        const double nowA = std::pow (10.0, ba / 20) - 1, nowP = std::pow (10.0, bp / 20) - 1;
        auto xOf = [&] (double f) { return r.getX() + 6 + (r.getWidth() - 12) * (float) (std::log (f / 200) / std::log (100.0)); };
        auto yOf = [&] (double db) { return r.getBottom() - 14 - (r.getHeight() - 22) * (float) juce::jlimit (0.0, 1.0, db / 10); };
        auto curve = [&] (double a, double p) { juce::Path c; for (int i = 0; i <= 120; ++i) { const double f = 200 * std::pow (100.0, i / 120.0); const double mb = std::sqrt (std::pow (10, dn::biquadMagDb (bpC, f, fs) / 10)), ma = std::sqrt (std::pow (10, dn::biquadMagDb (hpC, f, fs) / 10));
            const double db = 20 * std::log10 (1 + p * mb + a * ma); const float x = xOf (f), y = yOf (db); i ? c.lineTo (x, y) : c.startNewSubPath (x, y); } return c; };
        { const float dash[2] = { 4, 3 }; juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, curve (kA, kP), dash, 2); g.setColour (juce::Colours::white.withAlpha (0.3f)); g.fillPath (d); }
        auto now = curve (std::min (kA, nowA), std::min (kP, nowP)); juce::Path f = now; f.lineTo (r.getRight() - 6, yOf (0)); f.lineTo (r.getX() + 6, yOf (0)); f.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc8b6ff).withAlpha (0.25f), xOf (3200), 0, col.withAlpha (0.3f), xOf (14000), 0, false)); g.fillPath (f);
        glowStroke (g, now, col, 2.f, 10);
        g.setFont (font (9.5f)); g.setColour (ui::dim()); for (auto [fq, t] : { std::pair<double, const char*> { 1000, "1k" }, { 3000, "3k" }, { 10000, "10k" } }) g.drawText (t, juce::Rectangle<float> (xOf (fq) - 14, r.getBottom() - 13, 28, 12), juce::Justification::centred);
        g.setColour (ui::text().withAlpha (0.8f)); g.setFont (font (10.5f));
        g.drawText ("+" + juce::String (bp, 1) + " dB", juce::Rectangle<float> (xOf (3200) - 30, r.getY() + 4, 60, 13), juce::Justification::centred);
        g.drawText ("+" + juce::String (ba, 1) + " dB", juce::Rectangle<float> (xOf (12000) - 30, r.getY() + 4, 60, 13), juce::Justification::centred);
    }
private:
    float ba = 0, bp = 0;
};

// ---------------------------------------------------------------- SMOOTH (supresor de resonancias)
class SmoothCard : public ModuleCard
{
public:
    // DEPTH grande · SHARPNESS / SELECTIVITY arriba a los lados · MIX abajo · SOFT / HARD / DELTA · espectro en vivo con lo que se quita y el rango LOW–HIGH arrastrable
    SmoothCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "depth", col, pctFmt);
        knob (knobs, atts, "sharp", col, pctFmt, false); knob (knobs, atts, "sel", col, pctFmt, false); knob (knobs, atts, "mix", col, pctFmt, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[0]->setTooltip (juce::String::fromUTF8 ("DEPTH: how much harsh resonances are reduced (and how far)"));
        knobs[1]->setTooltip (juce::String::fromUTF8 ("SHARPNESS: high = narrow, precise peaks · low = wider areas"));
        knobs[2]->setTooltip (juce::String::fromUTF8 ("SELECTIVITY: high = only what sticks out a lot · low = works more evenly"));
        knobs[3]->setTooltip (juce::String::fromUTF8 ("MIX: parallel blend with the original voice"));
        hardP = proc.param (s.type, s.inst, "hard"); loP = proc.param (s.type, s.inst, "lo"); hiP = proc.param (s.type, s.inst, "hi");
        const char* nm[2] = { "SOFT", "HARD" };
        for (int i = 0; i < 2; ++i)
        {
            auto* b = modeB.add (new juce::TextButton (nm[i])); addAndMakeVisible (b); b->getProperties().set ("col", (juce::int64) col.getARGB());
            b->setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.85f)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111214)); b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.8f));
            b->onClick = [this, i] { hardP->beginChangeGesture(); hardP->setValueNotifyingHost ((float) i); hardP->endChangeGesture(); syncMode(); };
            b->setTooltip (i ? juce::String::fromUTF8 ("HARD: firmer and faster") : juce::String::fromUTF8 ("SOFT: gentle and musical"));
        }
        deltaB.setButtonText ("DELTA"); deltaB.setClickingTogglesState (true); addAndMakeVisible (deltaB); deltaAtt = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "delta"), deltaB);
        deltaB.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffec4899).withAlpha (0.85f)); deltaB.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111214));
        deltaB.getProperties().set ("col", (juce::int64) juce::Colour (0xffec4899).getARGB());
        deltaB.setTooltip (juce::String::fromUTF8 ("DELTA: hear only what is being removed"));
        spec.fill (-120); red.fill (0); syncMode();
    }
    void syncMode() { const bool h = hardP->getValue() > 0.5f; modeB[0]->setToggleState (! h, juce::dontSendNotification); modeB[1]->setToggleState (h, juce::dontSendNotification); }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 62, 104, 124, 124);
        knobs[1]->setBounds (14, 110, 52, 52); knobs[2]->setBounds (getWidth() - 66, 110, 52, 52); knobs[3]->setBounds (16, 184, 48, 48);
        const int bw = (getWidth() - 28 - 8) / 3; modeB[0]->setBounds (14, 262, bw, 24); modeB[1]->setBounds (14 + bw + 4, 262, bw, 24); deltaB.setBounds (14 + 2 * (bw + 4), 262, bw, 24);
    }
    juce::Rectangle<float> graphArea() const { return { 14, 298, (float) getWidth() - 28, (float) getHeight() - 356 }; }
    float f2x (float f) const { const auto r = graphArea(); return r.getX() + r.getWidth() * (float) (std::log (f / 60.0) / std::log (20000.0 / 60.0)); }
    float x2f (float x) const { const auto r = graphArea(); return (float) (60.0 * std::pow (20000.0 / 60.0, juce::jlimit (0.f, 1.f, (x - r.getX()) / r.getWidth()))); }
    void tick() override
    {
        const int i = slot.inst;
        for (int b = 0; b < dn::ResoSmooth::NV; ++b)
        {
            const float sp = proc.smSpec[i][b].load(); spec[(size_t) b] = sp > spec[(size_t) b] ? sp : std::max (sp, spec[(size_t) b] - 1.5f);
            const float rr = proc.smRed[i][b].exchange (0.f); red[(size_t) b] = rr > red[(size_t) b] ? rr : std::max (rr, red[(size_t) b] - 0.6f);
        }
        const float g = proc.smGR[i].exchange (0.f); gr = g > gr ? g : std::max (g, gr - 0.4f);
        if ((hardP->getValue() > 0.5f) != modeB[1]->getToggleState()) syncMode();
        repaint (graphArea().expanded (4, 24).toNearestInt()); repaint (getWidth() - 80, 190, 80, 70);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        label (g, "DEPTH", { getWidth() / 2 - 62, 228, 124, 20 }, 15);
        auto small = [&] (juce::Slider* k, const char* t) { label (g, t, { k->getX() - 20, k->getBottom() - 2, k->getWidth() + 40, 13 }, 10.5f); label (g, k->getTextFromValue (k->getValue()), { k->getX() - 20, k->getBottom() + 10, k->getWidth() + 40, 13 }, 10.5f, ui::dim()); };
        small (knobs[1], "SHARPNESS"); small (knobs[2], "SELECTIVITY"); small (knobs[3], "MIX");
        g.setColour (ui::dim()); g.setFont (font (10)); g.drawText (juce::String::fromUTF8 ("REDUCTION"), getWidth() - 86, 200, 76, 14, juce::Justification::centred);
        g.setColour (gr > 0.3f ? juce::Colour (0xffec4899) : ui::text().withAlpha (0.8f)); g.setFont (font (15, true)); g.drawText ("-" + juce::String (gr, 1) + " dB", getWidth() - 86, 216, 76, 20, juce::Justification::centred);
        const auto r = graphArea(); if (r.getHeight() < 40) return;
        g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
        const float lo = (float) loP->convertFrom0to1 (loP->getValue()), hi = (float) hiP->convertFrom0to1 (hiP->getValue()), xl = f2x (lo), xh = f2x (hi);
        g.setColour (juce::Colours::white.withAlpha (0.035f)); g.fillRect (juce::Rectangle<float> (xl, r.getY(), xh - xl, r.getHeight() - 16));
        g.setColour (juce::Colours::white.withAlpha (0.06f)); for (float f : { 100.f, 1000.f, 10000.f }) g.drawVerticalLine ((int) f2x (f), r.getY(), r.getBottom() - 16);
        g.setFont (font (10.5f, true)); g.setColour (ui::text().withAlpha (0.75f));
        for (auto [f, t] : std::vector<std::pair<float, const char*>> { { 100, "100" }, { 300, "300" }, { 1000, "1k" }, { 3000, "3k" }, { 10000, "10k" } }) g.drawText (t, (int) f2x (f) - 16, (int) r.getBottom() - 15, 32, 14, juce::Justification::centred);
        // espectro de entrada (con un poco de inclinación para que la voz se vea pareja) y, encima, lo que se quita
        const int NV = dn::ResoSmooth::NV; const float top = r.getY() + 6, bot = r.getBottom() - 18;
        auto yS = [&] (int b) { const float db = spec[(size_t) b] + 3.f * std::log2 (dn::ResoSmooth::bandFreq (b) / 1000.f); return juce::jlimit (top, bot, bot - (bot - top) * (db + 84) / 78); };
        juce::Path sp; sp.startNewSubPath (r.getX(), bot);
        for (int b = 0; b < NV; ++b) sp.lineTo (f2x (dn::ResoSmooth::bandFreq (b)), yS (b));
        sp.lineTo (r.getRight(), bot); sp.closeSubPath(); g.setColour (juce::Colours::white.withAlpha (0.16f)); g.fillPath (sp);
        juce::Path rp; rp.startNewSubPath (r.getX(), top); bool any = false;
        for (int b = 0; b < NV; ++b) { const float rr = red[(size_t) b]; any |= rr > 0.2f; rp.lineTo (f2x (dn::ResoSmooth::bandFreq (b)), top + (bot - top) * 0.55f * juce::jlimit (0.f, 1.f, rr / 18.f)); }
        rp.lineTo (r.getRight(), top); rp.closeSubPath();
        if (any) { g.setGradientFill (juce::ColourGradient (juce::Colour (0xffec4899).withAlpha (0.75f), 0, top, juce::Colour (0xffec4899).withAlpha (0.15f), 0, top + (bot - top) * 0.5f, false)); g.fillPath (rp); }
        // asas del rango
        for (int h = 0; h < 2; ++h)
        {
            const float x = h ? xh : xl; const bool hot = dragH == h; g.setColour (col.withAlpha (hot ? 1.f : 0.7f)); g.fillRect (x - 0.75f, r.getY() + 4, 1.5f, bot - r.getY() - 4);
            g.fillEllipse (x - 6, r.getY() + 4, 12, 12);
            const auto tag = juce::Rectangle<float> (h ? x - 84 : x + 8, r.getY() + (h ? 36.f : 20.f), 76, 14).constrainedWithin (r.reduced (4, 0)); g.setColour (ui::text().withAlpha (0.85f)); g.setFont (font (10.5f, true));
            g.drawText ((h ? "HIGH " : "LOW ") + hzFmt (h ? hi : lo), tag, h ? juce::Justification::centredRight : juce::Justification::centredLeft);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto r = graphArea();
        if (r.contains (e.position))
        {
            const float dl = std::abs (e.position.x - f2x ((float) loP->convertFrom0to1 (loP->getValue()))), dh = std::abs (e.position.x - f2x ((float) hiP->convertFrom0to1 (hiP->getValue())));
            dragH = dl <= dh ? 0 : 1; (dragH ? hiP : loP)->beginChangeGesture(); setHandle (e.position.x);
        }
        else ModuleCard::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (dragH >= 0) setHandle (e.position.x); else ModuleCard::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (dragH >= 0) { (dragH ? hiP : loP)->endChangeGesture(); dragH = -1; repaint(); } else ModuleCard::mouseUp (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! graphArea().contains (e.position)) return;
        for (auto* q : { loP, hiP }) { q->beginChangeGesture(); q->setValueNotifyingHost (q->getDefaultValue()); q->endChangeGesture(); } repaint();
    }
    void setHandle (float x)
    {
        auto* q = dragH ? hiP : loP; const auto range = q->getNormalisableRange();
        float f = x2f (x); if (dragH) f = std::max (f, (float) loP->convertFrom0to1 (loP->getValue()) * 1.3f); else f = std::min (f, (float) hiP->convertFrom0to1 (hiP->getValue()) / 1.3f);
        q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (range.start, range.end, f))); repaint();
    }
private:
    juce::RangedAudioParameter *hardP, *loP, *hiP; juce::OwnedArray<juce::TextButton> modeB; juce::TextButton deltaB; std::unique_ptr<BA> deltaAtt;
    std::array<float, dn::ResoSmooth::NV> spec {}, red {}; float gr = 0; int dragH = -1;
};

// ---------------------------------------------------------------- GLASS (compresor transparente)
class GlassCard : public ModuleCard
{
public:
    // SQUEEZE grande · GAIN y MIX · medidor de reducción con historial (se ve que la ganancia se mueve lisa, sin bombear)
    GlassCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "squeeze", col, pctFmt);
        knob (knobs, atts, "gain", col, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; }, false);
        knob (knobs, atts, "mix", col, pctFmt, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[0]->setTooltip (juce::String::fromUTF8 ("SQUEEZE: how much it compresses. Slow leveler + gentle compressor: even pushed hard it doesn't pump or breathe"));
        knobs[1]->setTooltip (juce::String::fromUTF8 ("GAIN: makes up the level (manual, never moves on its own)"));
        knobs[2]->setTooltip (juce::String::fromUTF8 ("MIX: parallel blend with the uncompressed voice"));
        hist.assign (120, 0.f);
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 66, 104, 132, 132);
        knobs[1]->setBounds (getWidth() / 4 - 30, 268, 60, 60); knobs[2]->setBounds (getWidth() * 3 / 4 - 30, 268, 60, 60);
    }
    juce::Rectangle<float> graphArea() const { return { 14, 372, (float) getWidth() - 28, (float) getHeight() - 430 }; }
    void tick() override
    {
        const float g = proc.glGR[slot.inst].exchange (0.f); gr = g > gr ? g : std::max (g, gr - 0.35f);
        if (++hc >= 2) { hc = 0; hist.erase (hist.begin()); hist.push_back (gr); }
        repaint (graphArea().expanded (4, 24).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        label (g, "SQUEEZE", { getWidth() / 2 - 66, 236, 132, 20 }, 15);
        for (int k = 1; k <= 2; ++k) { auto* s = knobs[k]; label (g, k == 1 ? "GAIN" : "MIX", { s->getX() - 20, s->getBottom() - 2, s->getWidth() + 40, 14 }, 11); label (g, s->getTextFromValue (s->getValue()), { s->getX() - 20, s->getBottom() + 11, s->getWidth() + 40, 14 }, 11, ui::dim()); }
        const auto r = graphArea(); if (r.getHeight() < 40) return;
        g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
        const float top = r.getY() + 22, bot = r.getBottom() - 8; auto y = [&] (float db) { return top + (bot - top) * juce::jlimit (0.f, 1.f, db / 18.f); };
        g.setFont (font (9.5f)); for (int d : { 0, 6, 12, 18 }) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) y ((float) d), r.getX() + 24, r.getRight() - 6); g.setColour (ui::dim()); g.drawText (juce::String (d), juce::Rectangle<float> (r.getX() + 2, y ((float) d) - 6, 20, 12), juce::Justification::centredRight); }
        juce::Path p, f; const float x0 = r.getX() + 26, w = r.getRight() - 8 - x0;
        for (size_t i = 0; i < hist.size(); ++i) { const float x = x0 + w * (float) i / (float) (hist.size() - 1), yy = y (hist[i]); i ? p.lineTo (x, yy) : p.startNewSubPath (x, yy); }
        f = p; f.lineTo (x0 + w, top); f.lineTo (x0, top); f.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.35f), 0, top, col.withAlpha (0.02f), 0, bot, false)); g.fillPath (f); glowStroke (g, p, col, 1.8f, 8);
        g.setColour (ui::dim()); g.setFont (font (10)); g.drawText (juce::String::fromUTF8 ("REDUCTION"), juce::Rectangle<float> (r.getX() + 10, r.getY() + 4, 100, 14), juce::Justification::centredLeft);
        g.setColour (gr > 0.3f ? col.brighter (0.4f) : ui::text().withAlpha (0.8f)); g.setFont (font (13, true)); g.drawText ("-" + juce::String (gr, 1) + " dB", juce::Rectangle<float> (r.getRight() - 90, r.getY() + 3, 82, 16), juce::Justification::centredRight);
    }
private:
    std::vector<float> hist; float gr = 0; int hc = 0;
};

// ---------------------------------------------------------------- SMACK!! (realzador de batería)
class SmackCard : public ModuleCard
{
public:
    // KICK / SNARE · PUNCH grande · BODY, CRACK, TUNE, SUSTAIN a los lados · SMASH y MIX · estallido «SMACK!!» que salta con cada golpe
    SmackCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "punch", col, pctFmt);
        knob (knobs, atts, "body", col, pctFmt, false); knob (knobs, atts, "crack", col, pctFmt, false);
        knob (knobs, atts, "tune", col, [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " st"; }, false);
        knob (knobs, atts, "sustain", col, [] (double v) { return (v > 0.5 ? "+" : "") + juce::String (juce::roundToInt (v)) + "%"; }, false);
        knob (knobs, atts, "smash", col, pctFmt, false); knob (knobs, atts, "mix", col, pctFmt, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[0]->setTooltip (juce::String::fromUTF8 ("PUNCH: boosts the hit (up to +12 dB on the attack)"));
        knobs[1]->setTooltip (juce::String::fromUTF8 ("BODY: tone triggered by every hit (kick: the thump · snare: the body)"));
        knobs[2]->setTooltip (juce::String::fromUTF8 ("CRACK: the bright attack (kick: beater click · snare: wires and rim)"));
        knobs[3]->setTooltip (juce::String::fromUTF8 ("TUNE: tunes the BODY ±12 semitones"));
        knobs[4]->setTooltip (juce::String::fromUTF8 ("SUSTAIN: − dries the tail · + makes it ring longer"));
        knobs[5]->setTooltip (juce::String::fromUTF8 ("SMASH: heavy parallel compression with saturation: size and power"));
        knobs[6]->setTooltip (juce::String::fromUTF8 ("MIX: blend with the original drums"));
        snP = proc.param (s.type, s.inst, "snare");
        const char* nm[3] = { "KICK", "SNARE", "TOMS" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = modeB.add (new juce::TextButton (nm[i])); addAndMakeVisible (b); b->getProperties().set ("col", (juce::int64) col.getARGB());
            b->setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.9f)); b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111214)); b->setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.8f));
            b->onClick = [this, i] { snP->beginChangeGesture(); snP->setValueNotifyingHost (snP->convertTo0to1 ((float) i)); snP->endChangeGesture(); syncMode(); };
            b->setTooltip (juce::String::fromUTF8 (i == 0 ? "Tuned for kick" : i == 1 ? "Tuned for snare" : "Tuned for toms (TUNE: from floor tom to high tom)"));
        }
        syncMode();
    }
    int drum() const { return juce::roundToInt (snP->convertFrom0to1 (snP->getValue())); }
    void syncMode() { const int d = drum(); for (int i = 0; i < 3; ++i) modeB[i]->setToggleState (d == i, juce::dontSendNotification); }
    void layout() override
    {
        const int w = getWidth(), bw = (w - 28 - 8) / 3; for (int i = 0; i < 3; ++i) modeB[i]->setBounds (14 + i * (bw + 4), 98, bw, 24);
        knobs[0]->setBounds (w / 2 - 60, 134, 120, 120);
        knobs[1]->setBounds (16, 136, 50, 50); knobs[2]->setBounds (w - 66, 136, 50, 50);
        knobs[3]->setBounds (16, 216, 50, 50); knobs[4]->setBounds (w - 66, 216, 50, 50);
        knobs[5]->setBounds (w / 2 - 92, 300, 60, 60); knobs[6]->setBounds (w / 2 + 32, 300, 60, 60);
    }
    juce::Rectangle<float> burstArea() const { return { 14, 392, (float) getWidth() - 28, (float) getHeight() - 450 }; }
    void tick() override
    {
        const float h = proc.skHit[slot.inst].exchange (0.f); hit = h > hit ? h : std::max (h, hit * 0.86f);
        if (! modeB[drum()]->getToggleState()) syncMode();
        repaint (burstArea().expanded (4).toNearestInt());
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        label (g, "PUNCH", { getWidth() / 2 - 60, 254, 120, 20 }, 15);
        auto small = [&] (juce::Slider* k, const char* t) { label (g, t, { k->getX() - 22, k->getBottom() - 2, k->getWidth() + 44, 13 }, 10.5f); label (g, k->getTextFromValue (k->getValue()), { k->getX() - 22, k->getBottom() + 10, k->getWidth() + 44, 13 }, 10.5f, ui::dim()); };
        small (knobs[1], "BODY"); small (knobs[2], "CRACK"); small (knobs[3], "TUNE"); small (knobs[4], "SUSTAIN"); small (knobs[5], "SMASH"); small (knobs[6], "MIX");
        const auto r = burstArea(); if (r.getHeight() < 40) return;
        g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (r, 8);
        // estallido de cómic: crece y se enciende con cada golpe
        const auto c = r.getCentre(); const float k = 0.55f + 0.45f * hit, R = std::min (r.getWidth(), r.getHeight()) * 0.48f * k;
        juce::Path star; const int np = 14;
        for (int i = 0; i < np * 2; ++i) { const float a = (float) i / (np * 2) * juce::MathConstants<float>::twoPi - 1.4f, rr = (i % 2 ? 0.62f : 1.f) * R * (1 + 0.08f * std::sin ((float) i * 2.3f)); const juce::Point<float> q (c.x + std::cos (a) * rr * 1.35f, c.y + std::sin (a) * rr); i ? star.lineTo (q) : star.startNewSubPath (q); }
        star.closeSubPath();
        g.setColour (col.withAlpha (0.18f + 0.8f * hit)); g.fillPath (star); g.setColour (juce::Colour (0xfffde047).withAlpha (0.3f + 0.7f * hit)); g.strokePath (star, juce::PathStrokeType (2.f));
        g.setColour (juce::Colours::white.withAlpha (0.45f + 0.55f * hit)); g.setFont (font (16 + 10 * hit, true)); g.drawText ("SMACK!!", r, juce::Justification::centred);
    }
private:
    juce::RangedAudioParameter* snP; juce::OwnedArray<juce::TextButton> modeB; float hit = 0;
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
        knob (knobs, atts, "amt", col, pctFmt); knob (knobs, atts, "speed", col, pctFmt); knob (knobs, atts, "sens", col, pctFmt); knob (knobs, atts, "trans", kFree, pctFmt);
        knobs[3]->onValueChange = [this] { repaint (status().toNearestInt()); };
        for (int i = 0; i < 2; ++i) { auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (echoTimes (3 + i), 1); cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, i ? "scale" : "key"), *c)); }
    }
    static inline const juce::Colour kOut { 0xff2fe6ff }, kFree { 0xffa56bff };
    juce::Rectangle<float> tuner() const { return { 14, 100, (float) getWidth() - 28, 90 }; }
    juce::Rectangle<float> status() const { return { 14, 198, (float) getWidth() - 28, 26 }; }
    void layout() override
    {
        knobs[0]->setBounds (20, 236, 108, 108);                                     // MIX
        knobs[1]->setBounds (getWidth() - 168, 232, 58, 58); knobs[2]->setBounds (getWidth() - 86, 232, 58, 58);   // SPEED · SENSITIVITY
        knobs[3]->setBounds (getWidth() - 127, 310, 58, 58);                                                         // TRANSITION
        const int w = getWidth() / 2; combos[0]->setBounds (14, 420, w - 22, 28); combos[1]->setBounds (w + 8, 420, w - 22, 28);
    }
    void tick() override
    {
        auto& pf = proc.pf[slot.inst]; const float a = pf.noteIn.load(), b = pf.noteOut.load(); const bool v = a >= 0 && isOn();
        const float tIn = v ? (a - b) * 100 : 0.f, tOut = v ? pf.outCents.load() : 0.f, lk = v ? pf.lockAmt.load() : 0.f;
        const float nIn = needleIn + (tIn - needleIn) * 0.35f, nOut = needleOut + (tOut - needleOut) * 0.35f;
        const bool locked = lk > 0.5f;
        if (std::abs (nIn - needleIn) > 0.8f || std::abs (nOut - needleOut) > 0.8f || v != shownV || b != shownOut || locked != shownLock || std::abs (lk - shownLk) > 0.05f)
        { needleIn = nIn; needleOut = nOut; shownV = v; shownOut = b; shownLock = locked; shownLk = lk; repaint (tuner().getUnion (status()).toNearestInt().expanded (2)); }
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        // ---- afinador: −50 … +50 cents, círculo = voz, marca cian = salida
        { const auto r = tuner(); g.setColour (juce::Colour (0xff1c1d20)); g.fillRoundedRectangle (r, 8);
          const float x0 = r.getX() + 16, x1 = r.getRight() - 16, cy = r.getY() + 56; auto xOf = [&] (float c) { return x0 + (x1 - x0) * (juce::jlimit (-50.f, 50.f, c) + 50) / 100; };
          g.setColour (ui::dim()); g.setFont (font (10)); g.drawText ("-50", juce::Rectangle<float> (x0 - 4, r.getY() + 8, 30, 12), juce::Justification::centredLeft); g.drawText ("+50", juce::Rectangle<float> (x1 - 26, r.getY() + 8, 30, 12), juce::Justification::centredRight);
          g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRect (x0, cy - 0.75f, x1 - x0, 1.5f); g.fillRect (xOf (0) - 0.75f, cy - 8, 1.5f, 16.f);
          static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; const int k = (int) std::lround (shownOut);
          g.setFont (font (15, true)); g.setColour (shownV ? ui::text() : ui::dim()); g.drawText (shownV ? juce::String (nm[((k % 12) + 12) % 12]) + juce::String (k / 12 - 1) : juce::String::fromUTF8 ("—"), juce::Rectangle<float> (r.getCentreX() - 40, r.getY() + 6, 80, 18), juce::Justification::centred);
          if (shownV)
          {
            g.setColour (kOut); g.fillRoundedRectangle (xOf (needleOut) - 1.5f, cy - 12, 3, 24, 1.5f);
            const float cx = xOf (needleIn), R = 15; const bool inTune = std::abs (needleIn) <= 5.f;
            g.setColour (juce::Colour (0xff141416)); g.fillEllipse (cx - R, cy - R, 2 * R, 2 * R);
            if (inTune) { g.setColour (kOut.withAlpha (0.25f)); g.fillEllipse (cx - R, cy - R, 2 * R, 2 * R); }
            g.setColour (inTune ? kOut : juce::Colours::white); g.drawEllipse (cx - R, cy - R, 2 * R, 2 * R, 1.6f);
            const int ct = juce::roundToInt (needleIn); g.setFont (font (10, true)); g.drawText ((ct > 0 ? "+" : "") + juce::String (ct), juce::Rectangle<float> (cx - R, cy - 6, 2 * R, 12), juce::Justification::centred);
          }
          g.setFont (font (9)); g.setColour (ui::dim()); g.drawText (juce::String::fromUTF8 ("○ voice   ▮ output"), juce::Rectangle<float> (r.getX(), r.getBottom() - 15, r.getWidth(), 12), juce::Justification::centred); }
        // ---- estado: AFINANDO (nota asentada) · LIBRE (cambio de nota: no toca la voz)
        { const auto st = status(); const bool v = shownV; const juce::Colour c = ! v ? ui::dim() : shownLock ? kOut : kFree;
          g.setColour (juce::Colour (0xff121316)); g.fillRoundedRectangle (st, 13); g.setColour (c.withAlpha (v ? 0.6f : 0.2f)); g.drawRoundedRectangle (st.reduced (0.5f), 13, 1);
          const auto dot = juce::Rectangle<float> (st.getX() + 12, st.getCentreY() - 5, 10, 10); if (v) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (dot.expanded (4)); } g.setColour (c); g.fillEllipse (dot);
          const int tr = juce::roundToInt (knobs[3]->getValue());
          g.setFont (font (11.5f, true)); g.drawText (! v ? juce::String ("NO VOICE") : shownLock ? (tr >= 80 ? juce::String ("ROBOT · ") + juce::String (juce::jmin (100, (tr - 80) * 5)) + "%" : juce::String ("TUNING")) : (tr > 0 ? juce::String::fromUTF8 ("NOTE CHANGE · ") + juce::String (tr) + "%" : juce::String::fromUTF8 ("FREE · NOTE CHANGE")), st.withTrimmedLeft (30).withTrimmedRight (70), juce::Justification::centredLeft);
          const auto bar = juce::Rectangle<float> (st.getRight() - 64, st.getCentreY() - 3, 50, 6); g.setColour (juce::Colour (0xff23262c)); g.fillRoundedRectangle (bar, 3);
          g.setColour (kOut); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.f, 1.f, shownLk)), 3); }
        // ---- etiquetas
        label (g, "MIX", { 0, 346, 148, 18 }, 13);
        { const int sx[2] = { knobs[1]->getBounds().getCentreX(), knobs[2]->getBounds().getCentreX() }; const char* nm[2] = { "SPEED", "SENSITIVITY" };
          for (int i = 0; i < 2; ++i) label (g, nm[i], { sx[i] - 45, 290, 90, 16 }, 11);
          const auto t = knobs[3]->getBounds(); label (g, "TRANSITION", { t.getCentreX() - 60, t.getBottom() + 1, 120, 16 }, 11, kFree);
          g.setColour (ui::dim()); g.setFont (font (9)); g.drawText (juce::String::fromUTF8 ("0 = free · 80+ = flattens · 100 = robot"), juce::Rectangle<int> (t.getCentreX() - 90, t.getBottom() + 16, 180, 12), juce::Justification::centred); }
        const int w = getWidth() / 2; label (g, "KEY", { 0, 402, w, 16 }, 12); label (g, "SCALE", { w, 402, w, 16 }, 12);
    }
private:
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt; float shownOut = -1, needleIn = 0, needleOut = 0, shownLk = 0; bool shownV = false, shownLock = false;
};

// ---------------------------------------------------------------- LIMITER
class LimiterCard : public ModuleCard
{
public:
    LimiterCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "gain", col, [] (double v) { return "+" + juce::String (v, 1) + " dB"; });
        knob (knobs, atts, "ceil", col, [] (double v) { return juce::String (v, 1) + " dB"; });
        knob (knobs, atts, "rel", col, [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; });
        addAndMakeVisible (autoB); autoB.setClickingTogglesState (true);
        autoB.getProperties().set ("col", (juce::int64) col.getARGB()); autoB.setColour (juce::TextButton::buttonOnColourId, col.withAlpha (0.85f));
        autoB.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff111214)); autoB.setColour (juce::TextButton::textColourOffId, ui::text().withAlpha (0.8f));
        autoB.setTooltip ("Compensates GAIN at the output: hear the limiter without the level going up");
        autoAtt = std::make_unique<BA> (proc.apvts, pid (s.type, s.inst, "auto"), autoB);
    }
    void layout() override
    {
        autoB.setBounds (getWidth() - 96, 92, 82, 22);
        knobs[0]->setBounds (getWidth() / 2 - 62, 96, 124, 124);
        knobs[1]->setBounds (getWidth() / 4 - 32, 330, 64, 64); knobs[2]->setBounds (3 * getWidth() / 4 - 32, 330, 64, 64);
    }
    juce::Rectangle<float> meter() const { return { 20, 268, (float) getWidth() - 40, 16 }; }
    void tick() override
    {
        const float r = isOn() ? proc.grLim[slot.inst].exchange (0.f) : 0.f;
        gr = r > gr ? r : std::max (r, gr - 0.5f);
        if (gr >= hold || juce::Time::getMillisecondCounter() - holdT > 1500) { hold = gr; holdT = juce::Time::getMillisecondCounter(); }
        repaint (0, 250, getWidth(), 76); repaint (0, 424, getWidth(), 28);
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "GAIN", { 0, 222, getWidth(), 20 }, 15);
        label (g, juce::String::fromUTF8 ("REDUCTION"), { 0, 250, getWidth(), 14 }, 10.5f, ui::dim());
        const auto m = meter(); const int seg = 20; const float sw = m.getWidth() / seg;
        g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (m.expanded (3), 4);
        for (int k = 0; k < seg; ++k)   // 0 … −20 dB de derecha a izquierda (como los limitadores de mastering)
        {
            const bool lit = gr > (float) k + 0.5f; const auto c = k < 6 ? juce::Colour (0xffffc04d) : col;
            g.setColour (lit ? c : c.withAlpha (0.1f)); g.fillRoundedRectangle (m.getRight() - (float) (k + 1) * sw + 1, m.getY(), sw - 2, m.getHeight(), 2);
        }
        if (hold > 0.3f) { g.setColour (juce::Colours::white); g.fillRect (m.getRight() - juce::jmin (hold, 20.f) * sw - 1, m.getY() - 3, 2.f, m.getHeight() + 6); }
        g.setFont (font (9)); g.setColour (ui::dim()); for (int d : { 0, 5, 10, 15, 20 }) g.drawText (d ? juce::String (-d) : juce::String ("0"), juce::Rectangle<float> (m.getRight() - (float) d * sw - 14, m.getBottom() + 3, 28, 11), juce::Justification::centred);
        label (g, "CEILING", { getWidth() / 4 - 50, 396, 100, 16 }, 11.5f); label (g, "RELEASE", { 3 * getWidth() / 4 - 50, 396, 100, 16 }, 11.5f);
        label (g, juce::String::fromUTF8 ("−") + juce::String (hold, 1) + " dB  ·  ceiling " + juce::String (knobs[1]->getValue(), 1) + " dB", { 0, 428, getWidth(), 18 }, 12, ui::text().withAlpha (0.85f), true);
    }
private:
    float gr = 0, hold = 0; juce::uint32 holdT = 0; juce::TextButton autoB { "AUTO GAIN" }; std::unique_ptr<BA> autoAtt;
};

// ---------------------------------------------------------------- URBAN TUNE (afinación dura)
class UrbanCard : public ModuleCard
{
public:
    static constexpr int HN = 140;   // ~4,5 s de historia a 30 fps
    UrbanCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "robot", col, pctFmt);
        knob (knobs, atts, "amt", col, pctFmt);
        for (int i = 0; i < 2; ++i) { auto* c = combos.add (new juce::ComboBox()); addAndMakeVisible (c); c->addItemList (echoTimes (3 + i), 1); cAtt.add (new CA (proc.apvts, pid (s.type, s.inst, i ? "scale" : "key"), *c)); }
        hin.fill (-1); hout.fill (-1);
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 58, 262, 116, 116); knobs[1]->setBounds (getWidth() - 74, 286, 56, 56);
        const int w = getWidth() / 2; combos[0]->setBounds (14, 432, w - 22, 26); combos[1]->setBounds (w + 8, 432, w - 22, 26);
    }
    juce::Rectangle<float> screen() const { return { 14, 96, (float) getWidth() - 28, 150 }; }
    void tick() override
    {
        auto& t = proc.ht[slot.inst]; const float a = t.noteIn.load(); const bool v = a >= 0 && isOn();
        hin[(size_t) wp] = v ? a : -1.f; hout[(size_t) wp] = v ? t.noteOut.load() + t.outCents.load() / 100.f : -1.f;   // salida = voz + corrección
        if (v) { cur = t.noteOut.load(); centre += (cur - centre) * 0.08f; }
        wp = (wp + 1) % HN; repaint (screen().toNearestInt().expanded (2));
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        const auto r = screen(); g.setColour (juce::Colour (0xff0a0a0d)); g.fillRoundedRectangle (r, 8);
        const float span = 7; auto yOf = [&] (float note) { return r.getCentreY() - (note - centre) / span * (r.getHeight() * 0.5f - 6); };
        static const char* nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int key = juce::roundToInt (combos[0]->getSelectedItemIndex()), sc = combos[1]->getSelectedItemIndex();
        auto inScale = [&] (int m) { if (sc <= 0) return true; static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 }; const int pc = ((m - juce::jmax (0, key)) % 12 + 12) % 12; for (int k = 0; k < 7; ++k) if ((sc == 1 ? maj : mnr)[k] == pc) return true; return false; };
        g.saveState(); g.reduceClipRegion (r.toNearestInt());
        g.setFont (font (8.5f));
        for (int m = (int) std::floor (centre - span); m <= (int) std::ceil (centre + span); ++m)
        {
            const float y = yOf ((float) m); const bool ok = inScale (m);
            g.setColour (juce::Colours::white.withAlpha (ok ? 0.10f : 0.03f)); g.drawHorizontalLine ((int) y, r.getX() + 24, r.getRight());
            if (ok) { g.setColour (ui::dim()); g.drawText (juce::String (nm[((m % 12) + 12) % 12]), juce::Rectangle<float> (r.getX() + 3, y - 5, 20, 10), juce::Justification::centredLeft); }
        }
        // voz (línea fina) y salida afinada (escalones de color)
        const float dx = (r.getWidth() - 26) / (float) (HN - 1);
        for (int pass = 0; pass < 2; ++pass)
        {
            const auto& h = pass ? hout : hin; juce::Path p; bool pen = false;
            for (int k = 0; k < HN; ++k) { const float v = h[(size_t) ((wp + k) % HN)]; const float x = r.getX() + 24 + (float) k * dx; if (v < 0) { pen = false; continue; } const float y = yOf (v); if (! pen) { p.startNewSubPath (x, y); pen = true; } else p.lineTo (x, y); }
            if (pass) ui::glowStroke (g, p, col, 2.4f, 8); else { g.setColour (juce::Colours::white.withAlpha (0.45f)); g.strokePath (p, juce::PathStrokeType (1.2f)); }
        }
        g.restoreState();
        const int k = (int) std::lround (cur);
        g.setColour (col); g.setFont (font (20, true)); g.drawText (cur >= 0 ? juce::String (nm[((k % 12) + 12) % 12]) + juce::String (k / 12 - 1) : juce::String::fromUTF8 ("—"), r.withTrimmedRight (10).withHeight (28).translated (0, 4), juce::Justification::centredRight);
        g.setFont (font (9)); g.setColour (ui::dim()); g.drawText (juce::String::fromUTF8 ("— voice    ▬ output"), r.withTrimmedLeft (28).withTop (r.getBottom() - 15), juce::Justification::centredLeft);
        label (g, "ROBOT", { getWidth() / 2 - 60, 380, 120, 18 }, 14);
        g.setColour (ui::dim()); g.setFont (font (9.5f)); g.drawText (juce::String::fromUTF8 ("more = more robotic · 100 % = instant jumps"), juce::Rectangle<int> (0, 398, getWidth(), 14), juce::Justification::centred);
        label (g, "MIX", { getWidth() - 96, 344, 100, 14 }, 10.5f);
        const int w = getWidth() / 2; label (g, "KEY", { 0, 416, w, 14 }, 11.5f); label (g, "SCALE", { w, 416, w, 14 }, 11.5f);
    }
private:
    juce::OwnedArray<juce::ComboBox> combos; juce::OwnedArray<CA> cAtt; std::array<float, HN> hin {}, hout {}; int wp = 0; float centre = 60, cur = -1;
};

// ---------------------------------------------------------------- HARMONIC EXCITER
// ---------------------------------------------------------------- NOISE REDUCTION
class NoiseCard : public ModuleCard
{
public:
    // supresor de ruido de un solo fader: MIX a la izquierda, medidor de reducción a la derecha
    NoiseCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        addAndMakeVisible (fader); fader.setSliderStyle (juce::Slider::LinearVertical); fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        fader.setColour (juce::Slider::trackColourId, col);
        fAtt = std::make_unique<SA> (proc.apvts, pid (s.type, s.inst, "ns"), fader); fader.setDoubleClickReturnValue (true, 40.0);
        fader.onValueChange = [this] { repaint(); };
    }
    void layout() override { fader.setBounds (34, 120, 60, 280); }
    juce::Rectangle<float> meter() const { return { (float) getWidth() - 96, 132, 22, 256 }; }
    void tick() override
    {
        const float r = isOn() ? -proc.nrRed[slot.inst].load() : 0.f;
        red = r > red ? red + (r - red) * 0.5f : std::max (r, red - 0.6f);
        peak = red >= peak || juce::Time::getMillisecondCounter() - peakT > 1500 ? (peakT = juce::Time::getMillisecondCounter(), red) : peak;
        repaint (meter().toNearestInt().expanded (60, 30));
    }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g);
        label (g, "MIX", { 4, 100, 120, 16 }, 11.5f, ui::dim());
        label (g, juce::String (juce::roundToInt (fader.getValue())) + " %", { 4, 404, 120, 22 }, 17.f, ui::text(), true);
        // medidor de reducción: 0 arriba … −30 dB abajo, segmentos que bajan cuando quita ruido
        const auto m = meter(); const int seg = 30; const float sh = m.getHeight() / seg;
        label (g, juce::String::fromUTF8 ("REDUCTION"), { (int) m.getX() - 40, 100, (int) m.getWidth() + 80, 16 }, 11.5f, ui::dim());
        g.setColour (juce::Colour (0xff08090b)); g.fillRoundedRectangle (m.expanded (3), 4);
        for (int k = 0; k < seg; ++k)
        {
            const bool lit = red > (float) k + 0.5f; const auto c = k < 6 ? col : k < 15 ? juce::Colour (0xffffc04d) : juce::Colour (0xffff4d4d);
            g.setColour (lit ? c : c.withAlpha (0.10f)); g.fillRoundedRectangle (m.getX(), m.getY() + (float) k * sh + 1, m.getWidth(), sh - 2, 1.5f);
        }
        if (peak > 0.5f) { g.setColour (juce::Colours::white); g.fillRect (m.getX() - 2, m.getY() + juce::jmin (peak, 30.f) * sh - 1, m.getWidth() + 4, 2.f); }
        g.setFont (font (9)); g.setColour (ui::dim());
        for (int d : { 0, 6, 12, 18, 24, 30 }) g.drawText (d ? juce::String (-d) : juce::String ("0"), juce::Rectangle<float> (m.getRight() + 6, m.getY() + (float) d * sh - 5, 26, 10), juce::Justification::centredLeft);
        label (g, (red > 0.05f ? "-" : "") + juce::String (red, 1) + " dB", { (int) m.getX() - 40, 404, (int) m.getWidth() + 80, 22 }, 17.f, red > 0.5f ? ui::text() : ui::dim(), true);
    }
private:
    juce::Slider fader; std::unique_ptr<SA> fAtt; float red = 0, peak = 0; juce::uint32 peakT = 0;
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

// ---------------------------------------------------------------- ANALOG DOUBLER
class DoublerCard : public ModuleCard
{
public:
    // MIX grande al centro · WIDTH y WARMTH a los lados · abajo TIMING / DRIFT / SPEED (dos bobinas giran mientras está activo)
    DoublerCard (DonatelloRackProcessor& p, Slot s, int pos) : ModuleCard (p, s, pos)
    {
        knob (knobs, atts, "mix", col, pctFmt);
        knob (knobs, atts, "width", col, pctFmt, false);
        knob (knobs, atts, "warm", col, pctFmt, false);
        knob (knobs, atts, "time", col, [] (double v) { return juce::String (v, 1) + " ms"; }, false);
        knob (knobs, atts, "drift", col, pctFmt, false);
        knob (knobs, atts, "speed", col, pctFmt, false);
        for (auto* k : knobs) k->onValueChange = [this] { repaint(); };
        knobs[3]->setTooltip (juce::String::fromUTF8 ("TIMING: gap between the voice and the tape copies"));
        knobs[4]->setTooltip (juce::String::fromUTF8 ("DRIFT: how much each tape's speed wanders (random, not periodic)"));
        knobs[5]->setTooltip (juce::String::fromUTF8 ("SPEED: how fast those variations change"));
    }
    void layout() override
    {
        knobs[0]->setBounds (getWidth() / 2 - 74, 108, 148, 148);
        knobs[1]->setBounds (14, 130, 52, 52); knobs[2]->setBounds (getWidth() - 66, 130, 52, 52);
        const int w = getWidth() / 3; for (int i = 0; i < 3; ++i) knobs[i + 3]->setBounds (i * w + w / 2 - 34, 324, 68, 68);
    }
    void tick() override { if (isOn()) { spin += 0.06f; repaint (0, 272, getWidth(), 44); } }
    void paint (juce::Graphics& g) override
    {
        ModuleCard::paint (g); label (g, "MIX", { 0, 262, getWidth(), 22 }, 17);
        const char* sn[2] = { "WIDTH", "WARMTH" };
        for (int k = 1; k < 3; ++k) { const auto kb = knobs[k]->getBounds(); label (g, sn[k - 1], { kb.getX() - 14, kb.getBottom() + 1, kb.getWidth() + 28, 13 }, 10);
            label (g, knobs[k]->getTextFromValue (knobs[k]->getValue()), { kb.getX() - 14, kb.getBottom() + 14, kb.getWidth() + 28, 13 }, 10.5f, col.brighter (0.3f)); }
        for (int m = 0; m < 2; ++m)   // dos máquinas de cinta
        {
            const float cx = (float) getWidth() / 2 + (m ? 44.f : -44.f), cy = 298, rr = 11;
            g.setColour (col.withAlpha (isOn() ? 0.75f : 0.3f)); g.drawEllipse (cx - rr, cy - rr, rr * 2, rr * 2, 1.4f);
            for (int j = 0; j < 3; ++j) { const float a = spin * (m ? 1.17f : 1.f) + (float) j * 2.094f; g.drawLine (cx, cy, cx + std::cos (a) * rr * 0.75f, cy + std::sin (a) * rr * 0.75f, 1.3f); }
            g.setColour (ui::dim()); g.setFont (font (9.5f)); g.drawText (m ? "B" : "A", juce::Rectangle<float> (cx + (m ? 14.f : -24.f), cy - 6, 10, 12), juce::Justification::centred);
        }
        g.setColour (col.withAlpha (0.35f)); g.drawLine ((float) getWidth() / 2 - 33, 298, (float) getWidth() / 2 + 33, 298, 1.f);
        const int w = getWidth() / 3; const char* nm[3] = { "TIMING", "DRIFT", "SPEED" };
        for (int i = 0; i < 3; ++i)
        {
            label (g, nm[i], { i * w, 394, w, 18 }, 12.5f);
            const auto box = juce::Rectangle<float> ((float) (i * w + 6), 414, (float) w - 12, 24); g.setColour (juce::Colour (0xff0b0c0f)); g.fillRoundedRectangle (box, 5);
            g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (box, 5, 1); label (g, knobs[i + 3]->getTextFromValue (knobs[i + 3]->getValue()), box.toNearestInt(), 12.5f);
        }
    }
private:
    float spin = 0;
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
        case Type::Delay: return std::make_unique<DelayCard> (p, s, pos);
        case Type::Preamp: return std::make_unique<PreampCard> (p, s, pos);
        case Type::PitchFix: return std::make_unique<PitchCard> (p, s, pos);
        case Type::Exciter: return std::make_unique<ExciterCard> (p, s, pos);
        case Type::NoiseRed: return std::make_unique<NoiseCard> (p, s, pos);
        case Type::Quad: return std::make_unique<QuadCard> (p, s, pos);
        case Type::Limiter: return std::make_unique<LimiterCard> (p, s, pos);
        case Type::HardTune: return std::make_unique<UrbanCard> (p, s, pos);
        case Type::Doubler:  return std::make_unique<DoublerCard> (p, s, pos);
        case Type::SweetAir: return std::make_unique<SweetAirCard> (p, s, pos);
        case Type::Smooth:   return std::make_unique<SmoothCard> (p, s, pos);
        case Type::Glass:    return std::make_unique<GlassCard> (p, s, pos);
        case Type::Smack:    return std::make_unique<SmackCard> (p, s, pos);
        default: return nullptr;
    }
}

} // namespace ui
