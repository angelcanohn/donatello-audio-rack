#include "PluginEditor.h"
#include "ui/SweetEQ.h"
#include "ui/Advanced.h"
using namespace rack;

juce::AudioProcessorEditor* DonatelloRackProcessor::createEditor() { return new DonatelloRackEditor (*this); }

// ------------------------------------------------------------ fader de opacidad en vivo dentro del menú «... → Background»
class BgOpacityItem : public juce::PopupMenu::CustomComponent
{
public:
    BgOpacityItem (float initial, juce::Colour acc, std::function<void (float)> changeCb, std::function<void (float)> commitCb)
        : juce::PopupMenu::CustomComponent (false), val (initial), accent (acc), onChange (std::move (changeCb)), onCommit (std::move (commitCb)) {}

    void getIdealSize (int& w, int& h) override { w = 224; h = 48; }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (12.f, 5.f);
        g.setFont (ui::font (12.f, true));
        g.setColour (ui::text());
        g.drawText ("Opacity", b.withHeight (16.f), juce::Justification::centredLeft);
        g.setColour (ui::dim());
        g.drawText (juce::String (juce::roundToInt (val * 100.f)) + "%", b.withHeight (16.f), juce::Justification::centredRight);

        const auto tr = trackRect();
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.fillRoundedRectangle (tr, 3.f);
        g.setColour (accent.withAlpha (0.92f));
        g.fillRoundedRectangle (tr.withWidth (tr.getWidth() * val), 3.f);
        const float tx = tr.getX() + tr.getWidth() * val;
        g.setColour (juce::Colours::white);
        g.fillEllipse (tx - 6.f, tr.getCentreY() - 6.f, 12.f, 12.f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (tx - 6.f, tr.getCentreY() - 6.f, 12.f, 12.f, 1.f);
    }
    void mouseDown (const juce::MouseEvent& e) override { updateFrom (e.position.x); }
    void mouseDrag (const juce::MouseEvent& e) override { updateFrom (e.position.x); }
    void mouseUp (const juce::MouseEvent& e) override { updateFrom (e.position.x); if (onCommit) onCommit (val); }
    void mouseMove (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

private:
    juce::Rectangle<float> trackRect() const { auto b = getLocalBounds().toFloat().reduced (14.f, 0.f); return { b.getX(), 29.f, b.getWidth(), 5.f }; }
    void updateFrom (float x)
    {
        const auto tr = trackRect();
        val = juce::jlimit (0.f, 1.f, (x - tr.getX()) / juce::jmax (1.f, tr.getWidth()));
        if (onChange) onChange (val);
        repaint();
    }
    float val = 0.82f; juce::Colour accent; std::function<void (float)> onChange, onCommit;
};

// ------------------------------------------------------------ contenido del rack (desplazable, sin signos «+», arrastre libre + doble clic)
class RackContent : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    static constexpr int kTop = 50;   // aire libre sobre las tarjetas dentro del viewport (total 80+50 = 130 px arriba)
    static constexpr int kBot = 86;   // aire libre en el piso debajo de las tarjetas (sombra en el piso + zona de arrastre)
    static constexpr int kGap = 26;   // separación limpia entre módulos (arrastre libre + doble clic para insertar)

    RackContent (DonatelloRackProcessor& p, RackRoot& e) : proc (p), ed (e) {}
    void rebuild (int h)
    {
        cards.clear(); cardH = juce::jmax (300, h - kTop - kBot);
        auto ch = proc.getChain(); std::map<int, int> count; for (auto& s : ch) count[(int) s.type]++;
        cards.push_back (ui::makeCard (proc, { Type::Input, 0 }, -1));
        for (int i = 0; i < (int) ch.size(); ++i) if (auto c = ui::makeCard (proc, ch[(size_t) i], i)) { c->instCount = count[(int) ch[(size_t) i].type]; cards.push_back (std::move (c)); }
        for (auto& c : cards)
        {
            addAndMakeVisible (*c);
            c->onAction = [this] (int pos, const juce::String& a) { if (a == "dup" && ! proc.duplicateModule (pos)) ed.toast (juce::String::fromUTF8 ("Max 4 copies of each module")); if (a == "del") proc.removeModule (pos); };
            c->selected = c->position == ed.selected; c->onSelect = [this] (ui::ModuleCard& card) { ed.selected = card.position; for (auto& k : cards) { k->selected = k.get() == &card; k->repaint(); } ed.repaint(); };
            c->onDragStart = [this] (ui::ModuleCard& card, const juce::MouseEvent&) { ed.startDragging ("move:" + juce::String (card.position), &card, juce::ScaledImage (card.createComponentSnapshot (card.getLocalBounds(), true, 0.6f)), true); };
        }
        layout();
    }
    void layout()
    {
        // INPUT y OUTPUT viven fijos en RackRoot; cada hueco mide exactamente kGap (26 px), sin signos «+»
        int x = 0;
        const bool hasMid = cards.size() > 2;
        if (hasMid)
        {
            x += kGap;
            for (size_t i = 1; i + 1 < cards.size(); ++i)
            {
                const int w = info (cards[i]->slot.type).width;
                cards[i]->setBounds (x, kTop, w, cardH);
                x += w + kGap;
            }
        }
        else
        {
            // Rack vacío (solo INPUT y OUTPUT): espacio limpio para ver el fondo y dar doble clic para añadir el primer módulo
            x = 260;
        }
        setSize (x, cardH + kTop + kBot);
    }
    void tick() { for (auto& c : cards) c->tick(); }
    // coloca INPUT (izquierda) y OUTPUT (derecha) fuera del área desplazable
    void pin (juce::Rectangle<int> left, juce::Rectangle<int> right)
    {
        if (cards.size() < 2) return;
        ed.addAndMakeVisible (*cards.front()); cards.front()->setBounds (left);
        ed.addAndMakeVisible (*cards.back()); cards.back()->setBounds (right);
    }
    bool isPinned (int pos) const { return pos < 0 || (pos + 2 == (int) cards.size()); }
    // navegación: posición de una tarjeta (−1 = INPUT) y selección
    juce::Rectangle<int> cardBounds (int pos) const { const size_t i = (size_t) (pos + 1); return i < cards.size() ? cards[i]->getBounds() : juce::Rectangle<int>(); }
    ui::ModuleCard* cardAt (int pos) const { const size_t i = (size_t) (pos + 1); return i < cards.size() ? cards[i].get() : nullptr; }
    int numCards() const { return (int) cards.size(); }
    int insertPosForX (int x) const
    {
        int pos = 0;
        for (size_t i = 1; i + 1 < cards.size(); ++i)
            if (x > cards[i]->getBounds().getCentreX()) pos = (int) i;
        return pos;
    }
    void select (int pos) { ed.selected = pos; for (auto& k : cards) { k->selected = k->position == pos; k->repaint(); } }
    // ---- reordenar arrastrando
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("move:"); }
    int dropIndex (int x) const { return insertPosForX (x); }
    void itemDragMove (const SourceDetails& d) override { dragging = true; lastDrag = d.localPosition.toInt(); marker = dropIndex (d.localPosition.x); repaint(); if (! isTimerRunning()) startTimerHz (60); }
    void itemDragExit (const SourceDetails&) override { dragging = false; stopTimer(); marker = -1; repaint(); }
    // al arrastrar cerca de un borde, el rack se desplaza solo (así se llega al principio o al final aunque no se vean)
    void timerCallback() override
    {
        auto* v = findParentComponentOfClass<juce::Viewport>(); if (! dragging || v == nullptr || ! ed.isDragAndDropActive()) { dragging = false; stopTimer(); return; }
        const int vx = lastDrag.x - v->getViewPositionX(), vw = v->getViewWidth(), edge = 140;
        int dx = 0; if (vx < edge) dx = -juce::jmax (4, (edge - vx) / 4); else if (vx > vw - edge) dx = juce::jmax (4, (vx - (vw - edge)) / 4);
        if (dx == 0) return; const int before = v->getViewPositionX(); v->setViewPosition (before + dx, 0); const int moved = v->getViewPositionX() - before;
        if (moved != 0) { lastDrag.x += moved; marker = dropIndex (lastDrag.x); repaint(); }
    }
    void itemDropped (const SourceDetails& d) override
    {
        const int from = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue(); int to = dropIndex (d.localPosition.x);
        int target = to; if (target > from) target -= 1; target = juce::jmax (0, target);
        dragging = false; stopTimer(); marker = -1; repaint(); if (target != from) proc.moveModule (from, target);
    }
    // fondo del rack y huecos entre módulos: mano para arrastrar, doble clic para insertar módulo, clic derecho como atajo
    void mouseMove (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            const int pos = insertPosForX (e.x);
            juce::PopupMenu m; m.addItem (1, "Add module here...");
            m.showMenuAsync (juce::PopupMenu::Options(), [this, pos] (int r) { if (r == 1) ed.openPicker (pos); });
            return;
        }
        if (auto* v = findParentComponentOfClass<juce::Viewport>()) { panView = v->getViewPositionX(); panX = e.getScreenX(); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        if (auto* v = findParentComponentOfClass<juce::Viewport>()) { const float sc = juce::Component::getApproximateScaleFactorForComponent (this); v->setViewPosition (panView - juce::roundToInt ((float) (e.getScreenX() - panX) / juce::jmax (0.1f, sc)), 0); }
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        ed.openPicker (insertPosForX (e.x));
    }
    void paint (juce::Graphics& g) override
    {
        // Aviso discreto únicamente cuando el rack está vacío (0 módulos intermedios)
        if (cards.size() <= 2)
        {
            const auto box = juce::Rectangle<float> ((float) getWidth() * 0.5f - 104.f, (float) kTop + (float) cardH * 0.5f - 22.f, 208.f, 44.f);
            g.setColour (juce::Colours::black.withAlpha (0.34f));
            g.fillRoundedRectangle (box, 12.f);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.drawRoundedRectangle (box, 12.f, 1.f);
            g.setColour (juce::Colours::white.withAlpha (0.62f));
            g.setFont (ui::font (12.5f));
            g.drawText ("Double-click to add module", box, juce::Justification::centred);
        }
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (marker < 0) return; const auto& c = cards[(size_t) marker]; const float x = marker == 0 ? (float) kGap * 0.5f : (float) c->getRight() + (float) kGap * 0.5f;
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (x - 2, (float) kTop + 10, 4, (float) cardH - 20, 2);
    }
private:
    DonatelloRackProcessor& proc; RackRoot& ed; std::vector<std::unique_ptr<ui::ModuleCard>> cards; int cardH = 510, marker = -1, panView = 0, panX = 0; bool dragging = false; juce::Point<int> lastDrag;
};

// ------------------------------------------------------------ menú visual de módulos
namespace pk {
using G = juce::Graphics; using R = juce::Rectangle<float>; using C = juce::Colour;
static void glowLine (G& g, const juce::Path& p, C c, float w) { ui::glowStroke (g, p, c, w, 10); }

// iconos pequeños de categoría
static void icon (G& g, Type t, R r, C c)
{
    g.setColour (c); const auto ct = r.getCentre(); const float s = r.getHeight();
    juce::PathStrokeType st (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); juce::Path p;
    switch (t)
    {
        case Type::Preamp: g.fillRoundedRectangle (ct.x - s * 0.18f, r.getY(), s * 0.36f, s * 0.6f, s * 0.18f); p.addCentredArc (ct.x, r.getY() + s * 0.4f, s * 0.3f, s * 0.3f, 0, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true); p.startNewSubPath (ct.x, r.getY() + s * 0.7f); p.lineTo (ct.x, r.getBottom()); g.strokePath (p, st); break;
        case Type::PitchFix: case Type::NoiseRed: { const float h[9] = { .2f, .5f, .3f, .9f, .4f, 1, .35f, .6f, .2f }; for (int k = 0; k < 9; ++k) { const float x = r.getX() + (float) k * s * 0.105f, hh = s * h[k] * (t == Type::NoiseRed ? 0.9f : 0.8f); g.fillRoundedRectangle (x, ct.y - hh / 2, 1.8f, hh, 0.9f); } p.startNewSubPath (r.getX() - 2, ct.y); p.lineTo (r.getX() + s * 0.95f, ct.y); g.strokePath (p, juce::PathStrokeType (1.f)); break; }
        case Type::Sweet: for (int k = 0; k < 4; ++k) { const float hh = s * (0.35f + 0.2f * (float) ((k * 7) % 4)); g.fillRoundedRectangle (r.getX() + (float) k * s * 0.24f, r.getBottom() - hh, s * 0.13f, hh, 1); } break;
        case Type::Dual: p.addCentredArc (ct.x, ct.y + s * 0.25f, s * 0.5f, s * 0.5f, 0, -1.6f, 1.6f, true); p.closeSubPath(); g.strokePath (p, st); { juce::Path n; n.startNewSubPath (ct.x, ct.y + s * 0.25f); n.lineTo (ct.x + s * 0.25f, ct.y - s * 0.05f); g.strokePath (n, st); } break;
        case Type::Silk: g.fillEllipse (ct.x - 2.5f, ct.y - 2.5f, 5, 5); for (int k = 1; k <= 2; ++k) { juce::Path a; const float rr = (float) k * s * 0.24f; a.addCentredArc (ct.x, ct.y, rr, rr, 0, 0.6f, 2.5f, true); juce::Path b; b.addCentredArc (ct.x, ct.y, rr, rr, 0, -2.5f, -0.6f, true); g.strokePath (a, st); g.strokePath (b, st); } break;
        case Type::Smack: { juce::Path st; for (int i = 0; i < 16; ++i) { const float a = (float) i / 16 * juce::MathConstants<float>::twoPi, rr = (i % 2 ? 0.25f : 0.5f) * s; const juce::Point<float> q (ct.x + std::cos (a) * rr, ct.y + std::sin (a) * rr); i ? st.lineTo (q) : st.startNewSubPath (q); } st.closeSubPath(); g.strokePath (st, juce::PathStrokeType (1.6f)); break; }
        case Type::Glass: g.drawRoundedRectangle (ct.x - s * 0.32f, r.getY() + s * 0.05f, s * 0.64f, s * 0.9f, 3, 1.8f); g.drawLine (ct.x - s * 0.15f, r.getY() + s * 0.25f, ct.x + s * 0.05f, r.getY() + s * 0.12f, 1.4f); break;
        case Type::Smooth: { juce::Path a; for (int k = 0; k <= 24; ++k) { const float u = (float) k / 24, x = r.getX() + u * s * 1.1f, y = ct.y + std::sin (u * 9) * s * 0.12f - (k == 9 || k == 16 ? s * 0.3f : 0.f); k ? a.lineTo (x, y) : a.startNewSubPath (x, y); } g.strokePath (a, st); break; }
        case Type::Triple: for (int k = 1; k <= 3; ++k) { const float rr = (float) k * s * 0.16f; g.drawEllipse (ct.x - rr, ct.y - rr, rr * 2, rr * 2, 1.8f); } break;
        case Type::SweetAir: { for (int k = 0; k < 3; ++k) { juce::Path a; const float yy = ct.y - s * 0.25f + (float) k * s * 0.25f; a.startNewSubPath (r.getX(), yy); a.cubicTo (r.getX() + s * 0.3f, yy - s * 0.18f, r.getX() + s * 0.6f, yy + s * 0.18f, r.getRight(), yy - s * 0.05f); g.strokePath (a, st); } break; }
        case Type::Echo: case Type::Delay: case Type::Exciter: g.drawEllipse (ct.x - s * 0.55f, ct.y - s * 0.32f, s * 0.64f, s * 0.64f, 1.8f); g.drawEllipse (ct.x - s * 0.1f, ct.y - s * 0.32f, s * 0.64f, s * 0.64f, 1.8f); break;
        case Type::Output: p.startNewSubPath (r.getX(), ct.y - s * 0.18f); p.lineTo (r.getX() + s * 0.25f, ct.y - s * 0.18f); p.lineTo (r.getX() + s * 0.55f, r.getY()); p.lineTo (r.getX() + s * 0.55f, r.getBottom()); p.lineTo (r.getX() + s * 0.25f, ct.y + s * 0.18f); p.lineTo (r.getX(), ct.y + s * 0.18f); p.closeSubPath(); g.strokePath (p, st);
            for (int k = 1; k <= 2; ++k) { juce::Path a; const float rr = (float) k * s * 0.2f; a.addCentredArc (r.getX() + s * 0.6f, ct.y, rr, rr, 0, 0.5f, 2.6f, true); g.strokePath (a, st); } break;
        case Type::Limiter: g.drawLine (r.getX(), r.getY() + s * 0.2f, r.getRight(), r.getY() + s * 0.2f, 1.8f); for (int k = 0; k < 5; ++k) { const float hh = s * (k % 2 ? 0.8f : 0.55f); g.fillRoundedRectangle (r.getX() + (float) k * s * 0.22f, r.getBottom() - hh, s * 0.12f, hh, 1); } break;
        case Type::HardTune: p.startNewSubPath (r.getX(), r.getBottom()); for (int k = 0; k < 4; ++k) { const float y = r.getBottom() - (float) (k + 1) * s * 0.24f; p.lineTo (r.getX() + (float) k * s * 0.25f, y); p.lineTo (r.getX() + (float) (k + 1) * s * 0.25f, y); } g.strokePath (p, st); break;
        case Type::Doubler: for (int k = 0; k < 2; ++k) { const float cx = r.getX() + s * (0.22f + 0.52f * (float) k); g.drawEllipse (cx - s * 0.2f, ct.y - s * 0.2f, s * 0.4f, s * 0.4f, 1.6f); g.fillEllipse (cx - 1.5f, ct.y - 1.5f, 3, 3); } break;
        case Type::Quad: for (int k = 0; k < 4; ++k) g.drawRoundedRectangle (r.getX() + (float) (k % 2) * s * 0.55f, r.getY() + (float) (k / 2) * s * 0.55f, s * 0.45f, s * 0.45f, 2, 1.6f); break;
        default: break;
    }
}

// ilustración de cada módulo (lado derecho de la tarjeta)
static void art (G& g, Type t, R r, C c, float tm)
{
    const auto ct = r.getCentre(); juce::Random rnd ((int) t * 31 + 5);
    switch (t)
    {
        case Type::Preamp:
        {
            const float rad = r.getHeight() * 0.34f;
            g.setFont (ui::font (10)); g.setColour (ui::text().withAlpha (0.7f));
            for (int v = 0; v <= 10; ++v) { const float a = juce::MathConstants<float>::pi * (1.25f + 1.5f * (float) v / 10); const float x = ct.x + (rad + 6) * std::sin (a), y = ct.y - (rad + 6) * std::cos (a);
                g.drawLine (x, y, ct.x + (rad + 1) * std::sin (a), ct.y - (rad + 1) * std::cos (a), 1); if (v % 2 == 0) g.drawText (juce::String (20 + v * 5), juce::Rectangle<float> (ct.x + (rad + 18) * std::sin (a) - 11, ct.y - (rad + 18) * std::cos (a) - 6, 22, 12), juce::Justification::centred); }
            { juce::Path sh; sh.addEllipse (ct.x - rad, ct.y - rad + 4, rad * 2, rad * 2); juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 12, {}).drawForPath (g, sh); }
            juce::ColourGradient kb (C (0xffef5a45), ct.x - rad * 0.4f, ct.y - rad * 0.5f, C (0xff7a1408), ct.x + rad * 0.4f, ct.y + rad, true); g.setGradientFill (kb); g.fillEllipse (ct.x - rad, ct.y - rad, rad * 2, rad * 2);
            const float a = juce::MathConstants<float>::pi * 1.25f + 1.2f; g.setColour (juce::Colours::white); g.drawLine (ct.x + rad * 0.3f * std::sin (a), ct.y - rad * 0.3f * std::cos (a), ct.x + rad * 0.9f * std::sin (a), ct.y - rad * 0.9f * std::cos (a), 2.5f); break;
        }
        case Type::PitchFix:
        { juce::Path p; for (int k = 0; k <= 80; ++k) { const float u = (float) k / 80, env = std::exp (-std::pow ((u - 0.55f) * 4.2f, 2)), y = ct.y - std::sin (u * 34 + tm * 3) * env * r.getHeight() * 0.38f; const float x = r.getX() + u * r.getWidth(); k ? p.lineTo (x, y) : p.startNewSubPath (x, y); } glowLine (g, p, c, 2); break; }
        case Type::Sweet:
        {
            juce::Path p; std::vector<juce::Point<float>> pts;
            for (int k = 0; k <= 60; ++k) { const float u = (float) k / 60; const float y = ct.y + r.getHeight() * (0.32f - 0.5f * (0.35f * std::exp (-std::pow ((u - 0.45f) * 6, 2)) + 0.7f * std::exp (-std::pow ((u - 0.78f) * 6, 2)) + 0.3f * u)); const float x = r.getX() + u * r.getWidth(); k ? p.lineTo (x, y) : p.startNewSubPath (x, y); if (k == 27 || k == 37 || k == 47 || k == 58) pts.push_back ({ x, y }); }
            g.setColour (c.withAlpha (0.06f)); for (int k = 1; k < 6; ++k) { g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) k / 6), r.getX(), r.getRight()); g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) k / 6), r.getY(), r.getBottom()); }
            glowLine (g, p, c, 2); for (auto pt : pts) { g.setColour (c.brighter (0.3f)); g.fillEllipse (pt.x - 4, pt.y - 4, 8, 8); } break;
        }
        case Type::Dual:
        {
            const auto f = r.withSizeKeepingCentre (r.getWidth() * 0.9f, r.getHeight() * 0.62f);
            g.setColour (C (0xff2a2016)); g.fillRoundedRectangle (f.expanded (3), 7);
            juce::ColourGradient face (C (0xfff1dfb3), f.getCentreX(), f.getY(), C (0xffc8a86e), f.getCentreX(), f.getBottom(), false); g.setGradientFill (face); g.fillRoundedRectangle (f, 5);
            const auto pv = juce::Point<float> (f.getCentreX(), f.getBottom() + f.getHeight() * 0.35f); const float rr = f.getHeight() * 1.0f;
            g.setColour (C (0xff3a2a18)); for (int k = 0; k <= 14; ++k) { const float a = -0.75f + 1.5f * (float) k / 14; g.drawLine (pv.x + rr * std::sin (a), pv.y - rr * std::cos (a), pv.x + (rr - (k % 2 ? 4.f : 8.f)) * std::sin (a), pv.y - (rr - (k % 2 ? 4.f : 8.f)) * std::cos (a), 1); }
            g.setColour (C (0xffc0392b)); { juce::Path rp; rp.addCentredArc (pv.x, pv.y, rr - 2, rr - 2, 0, 0.35f, 0.75f, true); g.strokePath (rp, juce::PathStrokeType (3)); }
            const float na = -0.35f + 0.15f * std::sin (tm * 2); g.setColour (C (0xff1a120a)); g.drawLine (pv.x, pv.y, pv.x + rr * 0.95f * std::sin (na), pv.y - rr * 0.95f * std::cos (na), 1.6f); break;
        }
        case Type::Silk:
        { juce::Path p; for (int k = 0; k <= 60; ++k) { const float u = (float) k / 60, y = ct.y - r.getHeight() * 0.18f + r.getHeight() * 0.5f * std::exp (-std::pow ((u - 0.55f) * 9, 2)); const float x = r.getX() + u * r.getWidth(); k ? p.lineTo (x, y) : p.startNewSubPath (x, y); } glowLine (g, p, c, 2.2f); break; }
        case Type::Triple:
        {
            for (int k = 0; k < 5; ++k)   // arcos de una nave que se pierden en la distancia
            {
                const float sc = 1 - (float) k * 0.17f, w = r.getHeight() * 0.85f * sc, h = r.getHeight() * 1.05f * sc; const float x = ct.x - w / 2, y = r.getBottom() - h;
                juce::Path a; a.startNewSubPath (x, r.getBottom()); a.lineTo (x, y + w / 2); a.addCentredArc (ct.x, y + w / 2, w / 2, w / 2, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false); a.lineTo (x + w, r.getBottom());
                g.setColour (c.withAlpha (0.12f + 0.1f * (float) k)); g.strokePath (a, juce::PathStrokeType (2.5f * sc + 1));
            }
            juce::ColourGradient lg (c.withAlpha (0.55f), ct.x, ct.y, c.withAlpha (0.f), ct.x, r.getBottom() + 10, false); g.setGradientFill (lg); g.fillRect (ct.x - 7, ct.y - r.getHeight() * 0.1f, 14.f, r.getHeight() * 0.45f);
            g.setColour (c.brighter (0.6f).withAlpha (0.8f)); g.fillRoundedRectangle (ct.x - 5, ct.y - r.getHeight() * 0.12f, 10, r.getHeight() * 0.24f, 5); break;
        }
        case Type::Delay:
        {
            const C cols[3] = { C (0xff2aa8f5), C (0xff9b5cf6), C (0xfff5b528) };
            for (int row = 0; row < 3; ++row)
            {
                const float y0 = r.getY() + r.getHeight() * (0.14f + 0.28f * (float) row);
                for (int k = 0; k < 6; ++k)
                {
                    const float x = r.getX() + r.getWidth() * (0.10f + (float) k * 0.14f + (float) row * 0.03f);
                    const float a = std::pow (0.72f, (float) k), h = r.getHeight() * 0.22f * a;
                    g.setColour (cols[row].withAlpha (0.28f + 0.7f * a));
                    g.fillRoundedRectangle (x, y0 + (r.getHeight() * 0.22f - h) * 0.5f, 4.f, h, 2.f);
                }
            }
            break;
        }
        case Type::Echo:
        { for (int k = 0; k < 7; ++k) { const float x = r.getX() + r.getWidth() * (0.15f + (float) k * 0.12f), a = std::pow (0.72f, (float) k), h = r.getHeight() * 0.8f * a; for (int d = 0; d < 6; ++d) { const float y = ct.y - h / 2 + h * (float) d / 6; g.setColour (c.withAlpha (0.25f + 0.7f * a)); g.fillRoundedRectangle (x, y, 3, h / 6 - 3, 1.5f); } } break; }
        case Type::SweetAir:
        {   // cintas de seda que suben y destellos suaves (aire)
            for (int k = 0; k < 4; ++k)
            {
                juce::Path w; const float off = (float) k * r.getHeight() * 0.09f;
                for (int j = 0; j <= 80; ++j) { const float u = (float) j / 80, y = r.getBottom() - r.getHeight() * (0.2f + 0.55f * u) - off + std::sin (u * 7 + (float) k) * r.getHeight() * 0.06f; j ? w.lineTo (r.getX() + u * r.getWidth(), y) : w.startNewSubPath (r.getX(), y); }
                glowLine (g, w, (k % 2 ? C (0xffc8b6ff) : c).withAlpha (0.45f + 0.15f * (float) k), 1.4f);
            }
            for (int k = 0; k < 7; ++k) { const float x = r.getX() + r.getWidth() * (0.55f + 0.4f * std::fmod ((float) k * 0.37f, 1.f)), y = r.getY() + r.getHeight() * (0.15f + 0.5f * std::fmod ((float) k * 0.61f, 1.f)), sz = 2.f + (float) (k % 3) * 1.5f;
                g.setColour (juce::Colours::white.withAlpha (0.5f + 0.4f * std::sin (tm * 2 + (float) k))); g.drawLine (x - sz, y, x + sz, y, 1.1f); g.drawLine (x, y - sz, x, y + sz, 1.1f); }
            break;
        }
        case Type::Exciter:
        {
            const auto b = r.withSizeKeepingCentre (r.getHeight() * 0.48f, r.getHeight() * 0.9f);
            juce::ColourGradient glow (c.withAlpha (0.45f), b.getCentreX(), b.getBottom() - 10, c.withAlpha (0.f), b.getCentreX(), b.getBottom() - 10 + b.getWidth() * 1.4f, true); g.setGradientFill (glow); g.fillEllipse (b.expanded (b.getWidth() * 0.8f).translated (0, b.getHeight() * 0.3f));
            juce::Path bulb; bulb.addRoundedRectangle (b.getX(), b.getY() + b.getHeight() * 0.12f, b.getWidth(), b.getHeight() * 0.72f, b.getWidth() * 0.45f);
            juce::ColourGradient gl (juce::Colours::white.withAlpha (0.25f), b.getX(), b.getY(), juce::Colours::white.withAlpha (0.05f), b.getRight(), b.getY(), false); g.setGradientFill (gl); g.fillPath (bulb);
            g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (bulb, juce::PathStrokeType (1.2f)); g.fillRoundedRectangle (b.getCentreX() - 3, b.getY(), 6, b.getHeight() * 0.14f, 2);
            for (int k = -1; k <= 1; ++k) { const float x = b.getCentreX() + (float) k * b.getWidth() * 0.2f; juce::Path f; f.startNewSubPath (x, b.getY() + b.getHeight() * 0.3f); f.lineTo (x, b.getY() + b.getHeight() * 0.72f); glowLine (g, f, C (0xffff9a3c), 2.2f); }
            g.setColour (C (0xff2a2d33)); g.fillRoundedRectangle (b.getX() - 3, b.getBottom() - b.getHeight() * 0.18f, b.getWidth() + 6, b.getHeight() * 0.18f, 4); break;
        }
        case Type::Smack:
        {   // golpes de batería: picos que saltan y un estallido de cómic
            juce::Path w; const float base = ct.y + r.getHeight() * 0.18f;
            for (int k = 0; k <= 200; ++k) { const float u = (float) k / 200, x = r.getX() + r.getWidth() * u, ph = std::fmod (u * 4.f + tm * 0.5f, 1.f), env = std::exp (-ph * 9.f);
                const float y = base - std::sin (u * 260) * r.getHeight() * 0.42f * env; k ? w.lineTo (x, y) : w.startNewSubPath (x, y); }
            glowLine (g, w, c, 1.3f);
            juce::Path st; const juce::Point<float> sc (r.getRight() - r.getWidth() * 0.22f, r.getY() + r.getHeight() * 0.32f); const float R = r.getHeight() * (0.22f + 0.04f * std::sin (tm * 6));
            for (int i = 0; i < 24; ++i) { const float a = (float) i / 24 * juce::MathConstants<float>::twoPi, rr = (i % 2 ? 0.55f : 1.f) * R; const juce::Point<float> q (sc.x + std::cos (a) * rr * 1.4f, sc.y + std::sin (a) * rr); i ? st.lineTo (q) : st.startNewSubPath (q); }
            st.closeSubPath(); g.setColour (juce::Colour (0xfffde047).withAlpha (0.85f)); g.fillPath (st); g.setColour (juce::Colour (0xff111214)); g.setFont (juce::FontOptions (R * 0.62f, juce::Font::bold)); g.drawText ("SMACK!!", juce::Rectangle<float> (sc.x - R * 1.4f, sc.y - R * 0.5f, R * 2.8f, R), juce::Justification::centred);
            break;
        }
        case Type::Glass:
        {   // onda dinámica (tenue) y la misma onda nivelada, lisa, detrás de un cristal
            juce::Path raw, lev;
            for (int k = 0; k <= 160; ++k) { const float u = (float) k / 160, x = r.getX() + r.getWidth() * u, env = 0.25f + 0.75f * std::abs (std::sin (u * 4.2f + 0.4f)) * (0.4f + 0.6f * std::abs (std::sin (u * 1.3f)));
                const float w = std::sin (u * 90 + tm * 3) * r.getHeight() * 0.4f; k ? raw.lineTo (x, ct.y + w * env) : raw.startNewSubPath (x, ct.y + w * env); k ? lev.lineTo (x, ct.y + w * (0.55f + 0.1f * env)) : lev.startNewSubPath (x, ct.y + w * (0.55f + 0.1f * env)); }
            g.setColour (juce::Colours::white.withAlpha (0.2f)); g.strokePath (raw, juce::PathStrokeType (1.f)); glowLine (g, lev, c, 1.4f);
            const auto gl = r.reduced (r.getWidth() * 0.18f, r.getHeight() * 0.08f); g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.12f), gl.getX(), gl.getY(), juce::Colours::white.withAlpha (0.02f), gl.getRight(), gl.getBottom(), false));
            g.fillRoundedRectangle (gl, 8); g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (gl, 8, 1.2f); break;
        }
        case Type::Smooth:
        {   // espectro con resonancias filosas (tenue) y la misma curva ya suavizada (brillante)
            juce::Path raw, soft; const float base = r.getBottom() - r.getHeight() * 0.25f;
            for (int k = 0; k <= 160; ++k)
            {
                const float u = (float) k / 160, x = r.getX() + r.getWidth() * u, tilt = base - r.getHeight() * 0.35f * std::sin (u * 3.f + 0.3f) - std::sin (u * 37) * r.getHeight() * 0.04f;
                float pk = 0; for (float c0 : { 0.33f, 0.52f, 0.71f }) pk += std::exp (-std::pow ((u - c0) * 70, 2)) * r.getHeight() * (0.28f + 0.05f * std::sin (tm * 2 + c0 * 9));
                k ? raw.lineTo (x, tilt - pk) : raw.startNewSubPath (x, tilt - pk); k ? soft.lineTo (x, tilt - pk * 0.15f) : soft.startNewSubPath (x, tilt - pk * 0.15f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.28f)); g.strokePath (raw, juce::PathStrokeType (1.1f)); glowLine (g, soft, c, 1.8f); break;
        }
        case Type::NoiseRed:
        { juce::Path p; for (int k = 0; k <= 120; ++k) { const float u = (float) k / 120, env = 0.25f + 0.75f * std::exp (-std::pow ((u - 0.5f) * 3, 2)), y = ct.y + (rnd.nextFloat() * 2 - 1) * env * r.getHeight() * 0.38f; const float x = r.getX() + u * r.getWidth(); k ? p.lineTo (x, y) : p.startNewSubPath (x, y); } glowLine (g, p, c, 1.2f); break; }
        case Type::Limiter:
        {   // onda que choca contra el techo
            const float top = r.getY() + r.getHeight() * 0.22f; juce::Path w;
            for (int k = 0; k <= 160; ++k) { const float u = (float) k / 160, a = std::sin (u * 38) * (0.3f + 0.7f * std::abs (std::sin (u * 3.1f))) * r.getHeight() * 0.42f; const float y = juce::jmax (top, ct.y - a); k ? w.lineTo (r.getX() + u * r.getWidth(), y) : w.startNewSubPath (r.getX(), y); }
            glowLine (g, w, c, 1.4f); g.setColour (C (0xffff4d4d)); g.drawLine (r.getX(), top, r.getRight(), top, 2.f); break;
        }
        case Type::HardTune:
        {   // escalera de notas: la voz (curva) y la salida en escalones
            juce::Path v, st; const float x0 = r.getX(), w = r.getWidth();
            for (int k = 0; k <= 100; ++k) { const float u = (float) k / 100, y = ct.y + r.getHeight() * (0.3f - 0.55f * u + 0.06f * std::sin (u * 40)); k ? v.lineTo (x0 + u * w, y) : v.startNewSubPath (x0, y); }
            g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (v, juce::PathStrokeType (1.f));
            for (int k = 0; k < 5; ++k) { const float y = ct.y + r.getHeight() * (0.3f - 0.55f * ((float) k + 0.5f) / 5); if (k) st.lineTo (x0 + w * (float) k / 5, y); else st.startNewSubPath (x0, y); st.lineTo (x0 + w * (float) (k + 1) / 5, y); }
            glowLine (g, st, c, 2.f); break;
        }
        case Type::Quad:
        {
            const C face[4] = { C (0xffc9cbd0), C (0xff1b1a19), C (0xff6c7a62), C (0xff151517) }, needle[4] = { C (0xfff0c272), C (0xfff3c27a), C (0xfff4ecd7), C (0xff7ee03a) };
            const float w = std::min (r.getHeight() * 0.5f, r.getWidth() * 0.46f), h = w * 0.68f, x0 = ct.x - w - 3 + 6, y0 = ct.y - h - 3;
            for (int k = 0; k < 4; ++k)
            {
                const R p (x0 + (float) (k % 2) * (w + 6), y0 + (float) (k / 2) * (h + 6), w, h);
                g.setColour (face[k]); g.fillRoundedRectangle (p, 4); g.setColour (k == 1 ? C (0xffb08a4a) : juce::Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (p, 4, 1);
                if (k == 0) { g.setColour (C (0xff1f56d6)); g.fillRect (p.getX() + p.getWidth() * 0.12f, p.getY() + 0.5f, p.getWidth() * 0.18f, p.getHeight() - 1); }
                const auto m = p.withWidth (p.getWidth() * 0.5f).reduced (4, 6).translated (2, 0);
                if (k < 3) { g.setColour (needle[k]); g.fillRoundedRectangle (m, 2); g.setColour (juce::Colours::black); const float a = -0.3f + 0.25f * std::sin (tm * 2 + (float) k); g.drawLine (m.getCentreX(), m.getBottom(), m.getCentreX() + m.getHeight() * std::sin (a), m.getBottom() - m.getHeight() * std::cos (a), 1); }
                else for (int j = 0; j < 6; ++j) { g.setColour (j < 4 ? needle[3] : C (0xffff3b30)); g.fillRect (m.getX() + (float) j * m.getWidth() / 6, m.getCentreY() - 2, m.getWidth() / 6 - 1.5f, 4.f); }
                const float kr = p.getHeight() * 0.28f; const auto kc = juce::Point<float> (p.getRight() - p.getWidth() * 0.24f, p.getCentreY());
                g.setColour (k == 3 ? C (0xffefe4c8) : k == 1 ? C (0xff2a2a2d) : C (0xffd4d6da)); g.fillEllipse (kc.x - kr, kc.y - kr, kr * 2, kr * 2); g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (kc.x - kr, kc.y - kr, kr * 2, kr * 2, 1.2f);
            }
            break;
        }
        case Type::Doubler:
        {   // dos bobinas de cinta y dos ondas casi iguales, levemente desfasadas
            const float rr = r.getHeight() * 0.2f;
            for (int k = 0; k < 2; ++k)
            {
                const auto rc = juce::Point<float> (ct.x + (k ? 1.f : -1.f) * rr * 1.25f, r.getY() + rr + 4);
                g.setColour (c.withAlpha (0.8f)); g.drawEllipse (rc.x - rr, rc.y - rr, rr * 2, rr * 2, 1.6f);
                for (int j = 0; j < 3; ++j) { const float a = tm * (k ? 1.3f : 1.f) + (float) j * 2.094f; g.drawLine (rc.x, rc.y, rc.x + std::cos (a) * rr * 0.7f, rc.y + std::sin (a) * rr * 0.7f, 1.4f); }
            }
            for (int k = 0; k < 2; ++k)
            {
                juce::Path w; for (int j = 0; j <= 100; ++j) { const float u = (float) j / 100, y = ct.y + r.getHeight() * 0.22f + std::sin (u * 22 + (float) k * 0.5f) * std::sin (u * 3.1f) * r.getHeight() * 0.16f; j ? w.lineTo (r.getX() + u * r.getWidth(), y) : w.startNewSubPath (r.getX(), y); }
                if (k) glowLine (g, w, c, 1.4f); else { g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (w, juce::PathStrokeType (1.f)); }
            }
            break;
        }
        case Type::Output:
        {
            for (int ch = 0; ch < 2; ++ch) { const float x = ct.x - 14 + (float) ch * 18, lvl = ch ? 0.72f : 0.8f; for (int k = 0; k < 10; ++k) { const float y = r.getBottom() - 6 - (float) (k + 1) * r.getHeight() * 0.085f; const bool lit = (float) k / 10 < lvl;
                const C cc = k > 7 ? C (0xffef4444) : k > 5 ? C (0xfffacc15) : C (0xff4ade80); g.setColour (lit ? cc : C (0xff2a2d33)); g.fillRect (x, y, 12.f, r.getHeight() * 0.07f); } }
            break;
        }
        default: break;
    }
}
static const char* category (Type t) { switch (t) { case Type::PitchFix: return "PITCH"; case Type::HardTune: return "PITCH"; case Type::Sweet: return "EQ"; case Type::Silk: return "DE-ESSER"; case Type::NoiseRed: return "NOISE"; case Type::Smooth: return "RESONANCE"; case Type::Dual: return "COMP"; case Type::Glass: return "COMP"; case Type::Quad: return "PARALLEL"; case Type::Limiter: return "LIMITER"; case Type::Triple: return "REVERB"; case Type::Echo: return "DELAY"; case Type::Delay: return "DELAY"; case Type::Doubler: return "DOUBLER"; case Type::SweetAir: return "AIR"; case Type::Smack: return "DRUMS"; case Type::Exciter: return "SATURATION"; case Type::Preamp: return "PREAMP"; case Type::Output: return "OUTPUT"; case Type::Input: return "INPUT"; default: return ""; } }
static const char* subtitle (Type t) { switch (t) { case Type::PitchFix: return "Pitch Correction"; case Type::HardTune: return "Hard Tune"; case Type::Sweet: return "Equalizer"; case Type::Silk: return "De-Esser"; case Type::NoiseRed: return "Noise Removal"; case Type::Smooth: return "Resonance"; case Type::Dual: return "FET + Opto"; case Type::Glass: return "Clean Comp"; case Type::Quad: return "Parallel Comp"; case Type::Limiter: return "Limiter"; case Type::Triple: return "Reverb"; case Type::Echo: return "Delay"; case Type::Delay: return "Triple Delay Engine"; case Type::Doubler: return "Doubler"; case Type::SweetAir: return "Presence"; case Type::Smack: return "Drums"; case Type::Exciter: return "Saturation"; case Type::Preamp: return "Preamp"; case Type::Output: return "Output Level"; case Type::Input: return "Gain & Level"; default: return ""; } }
static C tileColour (Type t) { switch (t) { case Type::Smack: return C (0xfff97316); case Type::Glass: return C (0xff93c5fd); case Type::Smooth: return C (0xff7dd3c0); case Type::SweetAir: return C (0xff9fd4ff); case Type::Preamp: return C (0xfff0522d); case Type::Sweet: return C (0xfff5b324); case Type::Dual: return C (0xffec4899); case Type::Silk: return C (0xff38c6f4); case Type::Triple: return C (0xff2bb5f0); case Type::Echo: return C (0xffff8a1f); case Type::Delay: return C (0xff2b6de0); case Type::Exciter: return C (0xffe0c79a); case Type::NoiseRed: return C (0xff7ddc3a); case Type::Output: return C (0xffd9dde3); case Type::Quad: return C (0xffe2b765); case Type::Limiter: return C (0xffff4d4d); case Type::HardTune: return C (0xffe056fd); case Type::Doubler: return C (0xff34d399); default: return juce::Colour (info (t).colour); } }
}

class ModulePicker : public juce::Component, private juce::Timer
{
public:
    // organizado por lo que hace cada módulo (se entiende de un vistazo) · buscador arriba · Enter añade el primero
    ModulePicker (DonatelloRackProcessor& p, int pos, std::function<void()> close) : proc (p), insertAt (pos), onClose (std::move (close))
    {
        setWantsKeyboardFocus (true); startTimerHz (30);
        search.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Search module…"), ui::dim()); search.setFont (ui::font (16));
        search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0e0f12)); search.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.16f));
        search.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff8b5cf6)); search.setColour (juce::TextEditor::textColourId, ui::text());
        search.setIndents (40, 8); search.onTextChange = [this] { relayout(); repaint(); };
        search.onEscapeKey = [this] { onClose(); };
        search.onReturnKey = [this] { for (auto& t : tiles) if (can (t.type)) { proc.addModule (t.type, insertAt); onClose(); return; } };
        addAndMakeVisible (search);
    }
    void visibilityChanged() override { if (isShowing()) search.grabKeyboardFocus(); }
    void focusGained (FocusChangeType) override { search.grabKeyboardFocus(); }
    juce::Rectangle<float> panel() const { const float w = std::min ((float) getWidth() - 40, 1180.f); return getLocalBounds().toFloat().withSizeKeepingCentre (w, std::min ((float) getHeight() - 24, 690.f)); }
    juce::Rectangle<float> closeBtn() const { const auto p = panel(); return { p.getRight() - 52, p.getY() + 24, 28, 28 }; }
    void resized() override { const auto p = panel(); search.setBounds (juce::Rectangle<float> (p.getCentreX() - 210, p.getY() + 20, 420, 38).toNearestInt()); relayout(); }

    struct Section { const char* name; Type icon; std::vector<Type> types; };
    static const std::vector<Section>& sections()
    {
        static const std::vector<Section> S {
            { "PITCH",         Type::PitchFix, { Type::PitchFix, Type::HardTune } },
            { "TONE & CLEANUP",   Type::Sweet,    { Type::Sweet, Type::Silk, Type::Smooth, Type::NoiseRed } },
            { "DYNAMICS",          Type::Limiter,  { Type::Dual, Type::Glass, Type::Quad, Type::Limiter } },
            { "SPACE & COLOR",   Type::Triple,   { Type::Triple, Type::Delay, Type::Doubler, Type::SweetAir } },
            { "DRUMS",           Type::Smack,    { Type::Smack } } };
        return S;
    }
    // título = nombre del módulo (igual que en el rack) · subtítulo = qué hace, en inglés
    static juce::String role (Type t) { return juce::String::fromUTF8 (info (t).name); }   // el nombre grande = el mismo que en la tarjeta del rack
    static juce::String detail (Type t) { switch (t) { case Type::PitchFix: return juce::String::fromUTF8 ("Pitch correction · natural"); case Type::HardTune: return juce::String::fromUTF8 ("Hard tune · robotic / urban"); case Type::Sweet: return juce::String::fromUTF8 ("Equalizer · analog EQ + analyzer"); case Type::Silk: return juce::String::fromUTF8 ("De-esser · tames the S\'s"); case Type::NoiseRed: return juce::String::fromUTF8 ("Noise · removes background noise"); case Type::Smooth: return juce::String::fromUTF8 ("Resonance · smooths harsh peaks"); case Type::Dual: return juce::String::fromUTF8 ("Compressor · FET + Opto"); case Type::Glass: return juce::String::fromUTF8 ("Clean comp · compresses invisibly"); case Type::Quad: return juce::String::fromUTF8 ("Parallel comp · 4 compressors"); case Type::Limiter: return juce::String::fromUTF8 ("Limiter · peak ceiling"); case Type::Triple: return juce::String::fromUTF8 ("Reverb · room, plate, hall"); case Type::Echo: return juce::String::fromUTF8 ("Delay · 3 delays"); case Type::Delay: return juce::String::fromUTF8 ("Triple H-Delay · slapback, stereo, long"); case Type::Doubler: return juce::String::fromUTF8 ("Doubler · tape ADT"); case Type::SweetAir: return juce::String::fromUTF8 ("Presence · open, clean air"); case Type::Smack: return juce::String::fromUTF8 ("Drums · huge kick, snare & toms"); case Type::Exciter: return juce::String::fromUTF8 ("Saturation · analog color"); default: return juce::String::fromUTF8 (pk::subtitle (t)); } }
    // palabras de búsqueda ocultas: nombres anteriores y en español (siguen encontrando el módulo)
    static juce::String keywords (Type t) { switch (t) { case Type::PitchFix: return "pitch fix afinador afinacion natural"; case Type::HardTune: return "urban tune autotune robot duro"; case Type::Sweet: return "sweet trick ecualizador pultec analizador"; case Type::Silk: return "deesser eses sibilancia"; case Type::NoiseRed: return "noise suppressor ruido supresor"; case Type::Smooth: return "resonancias aspero soothe"; case Type::Dual: return "dual comp compresor 1176 la2a fet opto"; case Type::Glass: return "compresor transparente"; case Type::Quad: return "quad blend compresion paralela"; case Type::Limiter: return "limitador techo"; case Type::Triple: return "triple space reverb room plate hall"; case Type::Echo: return "echology delay eco"; case Type::Delay: return "dimension x delay eco h-delay ping pong dual stereo slapback long tap blur autopan"; case Type::Doubler: return "analog doubler doblador cinta"; case Type::SweetAir: return "sweet air aire presencia brillo"; case Type::Smack: return "smack bateria bombo redoblante toms kick snare"; case Type::Exciter: return "saturacion armonicos"; default: return {}; } }
    bool matches (Type t) const
    {
        const auto q = search.getText().trim().toLowerCase(); if (q.isEmpty()) return true;
        const auto hay = (role (t) + " " + detail (t) + " " + keywords (t) + " " + info (t).name + " " + pk::category (t) + " " + juce::String::fromUTF8 (pk::subtitle (t))).toLowerCase()
                         .replace (juce::String::fromUTF8 ("ó"), "o").replace (juce::String::fromUTF8 ("í"), "i").replace (juce::String::fromUTF8 ("á"), "a").replace (juce::String::fromUTF8 ("é"), "e");
        const auto qq = q.replace (juce::String::fromUTF8 ("ó"), "o").replace (juce::String::fromUTF8 ("í"), "i").replace (juce::String::fromUTF8 ("á"), "a").replace (juce::String::fromUTF8 ("é"), "e");
        for (auto& w : juce::StringArray::fromTokens (qq, " ", "")) if (w.isNotEmpty() && ! hay.contains (w)) return false;
        return true;
    }
    struct Tile { Type type; juce::Rectangle<float> r; }; struct Head { int sec; juce::Rectangle<float> r; };
    void relayout()
    {
        tiles.clear(); heads.clear(); hover = -1;
        const auto p = panel().reduced (28, 0).withTrimmedTop (76).withTrimmedBottom (24);
        std::vector<std::pair<int, std::vector<Type>>> vis;
        for (int s = 0; s < (int) sections().size(); ++s) { std::vector<Type> v; for (auto t : sections()[(size_t) s].types) if (matches (t)) v.push_back (t); if (! v.empty()) vis.push_back ({ s, v }); }
        if (vis.empty()) return;
        const float headH = 34, gap = 14, rowGap = 12; const int n = (int) vis.size();
        const float th = juce::jmin (132.f, (p.getHeight() - n * headH - (float) (n - 1) * rowGap) / (float) n);
        float y = p.getY();
        for (auto& [s, v] : vis)
        {
            heads.push_back ({ s, { p.getX(), y, p.getWidth(), headH } }); y += headH;
            const int k = (int) v.size(); const float w = (p.getWidth() - (float) (k - 1) * gap) / (float) k;
            for (int i = 0; i < k; ++i) tiles.push_back ({ v[(size_t) i], { p.getX() + (float) i * (w + gap), y, w, th } });
            y += th + rowGap;
        }
    }
    bool can (Type t) const { return info (t).available && proc.freeInstance (t) >= 0; }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.66f));
        const auto p = panel(); { juce::Path sh; sh.addRoundedRectangle (p, 22); juce::DropShadow (juce::Colours::black, 40, {}).drawForPath (g, sh); }
        juce::ColourGradient pg (juce::Colour (0xff1c1e23), p.getX(), p.getY(), juce::Colour (0xff111215), p.getX(), p.getBottom(), false); g.setGradientFill (pg); g.fillRoundedRectangle (p, 22);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (p, 22, 1);
        g.setColour (ui::text()); g.setFont (ui::font (27, true)); g.drawText (juce::String::fromUTF8 ("Add module"), juce::Rectangle<float> (p.getX() + 32, p.getY() + 18, 320, 40), juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (ui::font (14)); g.drawText ("Esc to close", juce::Rectangle<float> (p.getRight() - 230, p.getY() + 24, 165, 28), juce::Justification::centredRight);
        { const auto x = closeBtn().reduced (6); g.setColour (closeHover ? juce::Colours::white : ui::text().withAlpha (0.85f)); g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 2.4f); g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 2.4f); }
        if (tiles.empty()) { g.setColour (ui::dim()); g.setFont (ui::font (17)); g.drawText (juce::String::fromUTF8 ("No module matches “") + search.getText() + juce::String::fromUTF8 ("”"), p.withTrimmedTop (90), juce::Justification::centredTop); return; }
        for (auto& h : heads)
        {
            const auto& S = sections()[(size_t) h.sec]; const auto c = pk::tileColour (S.icon);
            pk::icon (g, S.icon, { h.r.getX() + 2, h.r.getY() + 7, 20, 18 }, c);
            g.setFont (ui::font (15, true)); const auto name = juce::String::fromUTF8 (S.name); const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + name.length() * 2.6f;
            ui::spacedText (g, name, { h.r.getX() + 32, h.r.getY() + 4, 0, 24 }, 15, 2.6f, ui::text(), true);
            juce::ColourGradient lg (c.withAlpha (0.7f), h.r.getX() + 44 + tw, 0, juce::Colour (0xff8b5cf6).withAlpha (0.f), h.r.getRight(), 0, false); g.setGradientFill (lg); g.fillRect (h.r.getX() + 44 + tw, h.r.getY() + 15.5f, h.r.getRight() - (h.r.getX() + 44 + tw), 1.5f);
        }
        for (int i = 0; i < (int) tiles.size(); ++i)
        {
            const Type t = tiles[(size_t) i].type; const auto r = tiles[(size_t) i].r; const bool ok = can (t), hot = i == hover && ok; const auto c = pk::tileColour (t);
            juce::ColourGradient tg (juce::Colour (0xff20232a), r.getX(), r.getY(), juce::Colour (0xff15171b), r.getX(), r.getBottom(), false); g.setGradientFill (tg); g.fillRoundedRectangle (r, 14);
            { juce::ColourGradient gl (c.withAlpha (hot ? 0.30f : 0.18f), r.getX() + r.getWidth() * 0.18f, r.getCentreY(), c.withAlpha (0.f), r.getX() + r.getWidth() * 0.75f, r.getCentreY(), true); g.setGradientFill (gl); g.fillRoundedRectangle (r, 14); }
            { juce::Path bp; bp.addRoundedRectangle (r.reduced (0.5f), 14); if (hot) ui::glowStroke (g, bp, c, 2.2f, 14); else { g.setColour (c.withAlpha (0.55f)); g.strokePath (bp, juce::PathStrokeType (1.3f)); } }
            const float artW = juce::jmin (r.getWidth() * 0.36f, r.getHeight() * 1.5f);
            g.saveState(); juce::Path clip; clip.addRoundedRectangle (r, 14); g.reduceClipRegion (clip);
            pk::art (g, t, r.withWidth (artW).reduced (12, 14).translated (6, 0), c, phase); g.restoreState();
            const auto txt = r.withTrimmedLeft (artW + 10).reduced (8, 0).withTrimmedRight (6);
            const float big = juce::jlimit (16.f, 27.f, txt.getWidth() / 9.5f);
            g.setColour (ui::text()); g.setFont (ui::font (big, true)); g.drawFittedText (role (t), txt.withHeight (big * 1.25f).withCentre ({ txt.getCentreX(), r.getCentreY() - big * 0.42f }).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (ui::text().withAlpha (0.62f)); g.setFont (ui::font (juce::jmax (12.f, big * 0.56f))); g.drawFittedText (detail (t), txt.withHeight (22).withCentre ({ txt.getCentreX(), r.getCentreY() + big * 0.62f }).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            if (! ok)
            {
                g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 14);
                const juce::String why = ! info (t).available ? juce::String::fromUTF8 ("COMING SOON") : info (t).unique ? juce::String::fromUTF8 ("ALREADY IN THE RACK") : juce::String::fromUTF8 ("MAX 4 COPIES");
                g.setFont (ui::font (11, true)); const float bw = g.getCurrentFont().getStringWidthFloat (why) + 18; const juce::Rectangle<float> bd (r.getRight() - bw - 10, r.getY() + 10, bw, 22);
                g.setColour (juce::Colour (0xff2a2d33)); g.fillRoundedRectangle (bd, 11); g.setColour (juce::Colours::white.withAlpha (0.15f)); g.drawRoundedRectangle (bd, 11, 1);
                g.setColour (ui::text().withAlpha (0.85f)); g.drawText (why, bd, juce::Justification::centred);
            }
        }
    }
    void paintOverChildren (juce::Graphics& g) override   // lupa dentro del buscador
    { const auto sb = search.getBounds().toFloat(); const float cx = sb.getX() + 20, cy = sb.getCentreY(); g.setColour (ui::dim()); g.drawEllipse (cx - 7, cy - 8, 12, 12, 1.8f); g.drawLine (cx + 3, cy + 2, cx + 8, cy + 7, 2.f); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        int h = -1; for (int i = 0; i < (int) tiles.size(); ++i) if (tiles[(size_t) i].r.contains (e.position)) h = i;
        const bool ch = closeBtn().contains (e.position); if (h != hover || ch != closeHover) { hover = h; closeHover = ch; repaint(); }
        setMouseCursor ((h >= 0 && can (tiles[(size_t) h].type)) || ch ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! panel().contains (e.position) || closeBtn().contains (e.position)) { onClose(); return; }
        for (auto& t : tiles) if (t.r.contains (e.position) && can (t.type)) { proc.addModule (t.type, insertAt); onClose(); return; }
    }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { onClose(); return true; } return false; }
private:
    void timerCallback() override { phase += 0.033f; if (hover >= 0 && hover < (int) tiles.size()) repaint (tiles[(size_t) hover].r.toNearestInt()); }
    DonatelloRackProcessor& proc; int insertAt; std::function<void()> onClose; int hover = -1; bool closeHover = false; float phase = 0;
    juce::TextEditor search; std::vector<Tile> tiles; std::vector<Head> heads;
};

// ------------------------------------------------------------ editor
// Fundido suave S-curve a transparente en bordes izquierdo/derecho (se calcula una vez al cargar la imagen, 0% coste al pintar)
static juce::Image fadeSideEdges (const juce::Image& src, float edgeFrac = 0.16f)
{
    if (! src.isValid()) return {};
    auto im = src.convertedToFormat (juce::Image::ARGB).createCopy();
    juce::Image::BitmapData bd (im, juce::Image::BitmapData::readWrite);
    const int w = im.getWidth(), h = im.getHeight();
    for (int x = 0; x < w; ++x)
    {
        const float u = ((float) x + 0.5f) / (float) juce::jmax (1, w);
        float a = 1.f;
        if (edgeFrac > 0.f)
            a = juce::jmin (a, juce::jmin (u / edgeFrac, (1.f - u) / edgeFrac));
        a = juce::jlimit (0.f, 1.f, a);
        a = a * a * (3.f - 2.f * a);
        if (a >= 0.999f) continue;
        for (int y = 0; y < h; ++y)
            bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (a));
    }
    return im;
}

RackRoot::RackRoot (DonatelloRackProcessor& p) : proc (p)
{
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    auto resImg = [] (const char* name) { int sz = 0; const auto* d = BinaryData::getNamedResource (name, sz); return d ? juce::ImageCache::getFromMemory (d, sz) : juce::Image(); };
    skinBg[0]    = resImg ("bg_classic_jpg");
    skinLeft[0]  = resImg ("bg_classic_left_png");
    skinRight[0] = resImg ("bg_classic_right_png");
    skinBg[1]    = resImg ("bg_kawaii_jpg");
    skinLeft[1]  = resImg ("bg_kawaii_left_png");
    skinRight[1] = resImg ("bg_kawaii_right_png");
    kawaiiMid    = resImg ("bg_kawaii_mid_png");
    kawaiiBadge  = resImg ("bg_kawaii_badge_png");
    skinBg[2]    = resImg ("bg_rock_jpg");
    skinLeft[2]  = resImg ("bg_rock_left_png");
    skinRight[2] = resImg ("bg_rock_right_png");
    skinBg[3]    = resImg ("bg_epic_jpg");
    skinLeft[3]  = resImg ("bg_epic_left_png");
    skinRight[3] = resImg ("bg_epic_right_png");
    for (int i = 0; i < 4; ++i) skinBgFade[i] = fadeSideEdges (skinBg[i], 0.16f);
    loadCustomBgFromDisk();

    setLookAndFeel (&look);
    content = std::make_unique<RackContent> (proc, *this);
    // Sin barra gris de scroll: se navega arrastrando libremente cualquier zona del fondo o con rueda/trackpad
    view.setViewedComponent (content.get(), false); view.setScrollBarsShown (false, false, false, true); addAndMakeVisible (view);
    for (auto* b : { &prev, &next, &ab, &more }) { addAndMakeVisible (b); b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xd812141a)); }
    addAndMakeVisible (presets); presets.setTextWhenNothingSelected ("Default");
    presets.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xd812141a));
    presets.onChange = [this] { const auto n = presets.getText(); if (n.isNotEmpty() && n != proc.currentPreset) { proc.loadPreset (n); toast ("Preset: " + n); } };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    ab.onClick = [this] { proc.toggleAB(); ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B"); toast (proc.abIsB ? "Comparing: B" : "Comparing: A"); };
    ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B");
    more.onClick = [this] { presetMenu(); };
    proc.apvts.state.addListener (this);
    setSkin (configDir().getChildFile ("skin.txt").loadFileAsString().trim().getIntValue(), false);
    refreshPresets(); rebuild(); startTimerHz (30);
}
RackRoot::~RackRoot() { proc.apvts.state.removeListener (this); setLookAndFeel (nullptr); }

void RackRoot::loadCustomBgFromDisk()
{
    auto opF = configDir().getChildFile ("bg_opacity.txt");
    if (opF.existsAsFile()) bgOpacity = juce::jlimit (0.f, 1.f, opF.loadFileAsString().trim().getFloatValue());
    auto bgF = customBgFile();
    if (bgF.existsAsFile()) { customBg = juce::ImageFileFormat::loadFrom (bgF); customBgFade = fadeSideEdges (customBg, 0.16f); }
}
void RackRoot::saveBgOpacity()
{
    configDir().createDirectory();
    configDir().getChildFile ("bg_opacity.txt").replaceWithText (juce::String (bgOpacity, 3));
}
void RackRoot::chooseCustomBg()
{
    bgChooser = std::make_unique<juce::FileChooser> ("Choose background image", juce::File(), "*.png;*.jpg;*.jpeg;*.webp");
    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    bgChooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        auto img = juce::ImageFileFormat::loadFrom (f);
        if (! img.isValid()) { toast ("Could not read image"); return; }
        configDir().createDirectory();
        f.copyFileTo (customBgFile());
        customBg = img;
        customBgFade = fadeSideEdges (customBg, 0.16f);
        repaint();
        toast ("Custom background loaded");
    });
}
void RackRoot::clearCustomBg()
{
    customBgFile().deleteFile();
    customBg = {};
    customBgFade = {};
    repaint();
    toast ("Skin default background");
}

void RackRoot::rebuild()
{
    static constexpr int kOuterX = 56;
    static constexpr int kViewY  = 80;
    const int x = view.getViewPositionX();
    const int viewH = juce::jmax (260, getHeight() - kViewY);
    content->rebuild (viewH);
    const int inW = info (Type::Input).width, outW = info (Type::Output).width;
    const int availMidW = juce::jmax (120, getWidth() - (kOuterX + inW) - (outW + kOuterX));
    const int contentW = content->getWidth();
    const int cardY = kViewY + RackContent::kTop;
    const int cardH = juce::jmax (300, viewH - RackContent::kTop - RackContent::kBot);
    if (contentW < availMidW)
    {
        // Todo cabe sin scroll: centra INPUT + módulos + OUTPUT dejando márgenes laterales generosos para el fondo
        const int totalW = inW + contentW + outW;
        const int x0 = juce::jmax (kOuterX, (getWidth() - totalW) / 2);
        view.setBounds (x0 + inW, kViewY, contentW, viewH);
        view.setViewPosition (0, 0);
        content->pin ({ x0, cardY, inW, cardH }, { x0 + inW + contentW, cardY, outW, cardH });
    }
    else
    {
        view.setBounds (kOuterX + inW, kViewY, availMidW, viewH);
        view.setViewPosition (x, 0);
        content->pin ({ kOuterX, cardY, inW, cardH }, { getWidth() - outW - kOuterX, cardY, outW, cardH });
    }
    if (picker) picker->toFront (true); if (eqWin) eqWin->toFront (true);
    if (onIdealWidth) onIdealWidth (juce::jmax (1180, kOuterX + inW + contentW + outW + kOuterX));
    repaint();
}

void RackRoot::openSweetEQ (int inst)
{
    juce::Component::SafePointer<RackRoot> safe (this);
    if (onWantWidth) onWantWidth (1560);   // el EQ se abre con la ventana ancha: todos los controles a la vista
    eqWin = std::make_unique<ui::SweetEQ> (proc, inst, [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->eqWin.reset(); if (safe->onWantWidth) safe->onWantWidth (0); safe->repaint(); } }); });
    addAndMakeVisible (*eqWin); eqWin->setBounds (getLocalBounds()); eqWin->grabKeyboardFocus();
}
void RackRoot::openAdvanced (rack::Type t, int inst)
{
    juce::Component::SafePointer<RackRoot> safe (this);
    auto w = ui::makeAdvanced (proc, t, inst, [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->eqWin.reset(); if (safe->onWantWidth) safe->onWantWidth (0); safe->repaint(); } }); });
    if (! w) return; if (onWantWidth) onWantWidth (1560);   // como el EQ: la ventana se agranda para que quepan todos los controles
    eqWin = std::move (w); addAndMakeVisible (*eqWin); eqWin->setBounds (getLocalBounds()); eqWin->grabKeyboardFocus();
}
void RackRoot::openPicker (int pos)
{
    juce::Component::SafePointer<RackRoot> safe (this);
    picker = std::make_unique<ModulePicker> (proc, pos, [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->picker.reset(); safe->repaint(); } }); });
    addAndMakeVisible (*picker); picker->setBounds (getLocalBounds()); picker->grabKeyboardFocus();
}

void RackRoot::refreshPresets()
{
    presets.clear (juce::dontSendNotification); const auto n = proc.presetNames(); presets.addItemList (n, 1);
    presets.setSelectedItemIndex (juce::jmax (0, n.indexOf (proc.currentPreset)), juce::dontSendNotification);
}
void RackRoot::stepPreset (int d)
{
    const auto n = proc.presetNames(); const int i = (juce::jmax (0, n.indexOf (proc.currentPreset)) + d + n.size()) % n.size();
    proc.loadPreset (n[i]); refreshPresets(); toast ("Preset: " + n[i]);
}
void RackRoot::presetMenu()
{
    juce::PopupMenu m;
    m.addItem (7, juce::String::fromUTF8 ("Add module…"));
    m.addSeparator();
    m.addItem (1, "Save preset"); m.addItem (2, juce::String::fromUTF8 ("Save as…")); m.addItem (3, "Delete this preset", proc.currentPreset != "Default");
    m.addSeparator(); m.addItem (4, "Reset rack (INPUT only)"); m.addItem (5, "Open presets folder");
    juce::PopupMenu sz; for (int k : { 60, 72, 85, 100, 125, 150 }) sz.addItem (100 + k, juce::String (k) + " %"); sz.addSeparator(); sz.addItem (200, juce::String::fromUTF8 ("Auto-fit window (show all modules)"), true, fitOn); m.addSeparator(); m.addSubMenu (juce::String::fromUTF8 ("Window size"), sz);
    juce::PopupMenu sk;
    sk.addItem (300, "Classic", true, skin == 0);
    sk.addItem (301, "Kawaii", true, skin == 1);
    sk.addItem (302, "Rock", true, skin == 2);
    sk.addItem (303, "Epic", true, skin == 3);
    m.addSubMenu ("Skin", sk);
    juce::PopupMenu bg;
    bg.addCustomItem (900, std::make_unique<BgOpacityItem> (bgOpacity, accent(),
        [this] (float v) { bgOpacity = v; repaint(); },
        [this] (float v) { bgOpacity = v; saveBgOpacity(); repaint(); }));
    bg.addSeparator();
    bg.addItem (401, juce::String::fromUTF8 ("Choose image from computer…"));
    bg.addItem (402, "Use skin default background", customBg.isValid());
    m.addSubMenu ("Background", bg);
    m.addSeparator(); m.addItem (6, "www.angelcano.com");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [this] (int r)
    {
        auto askName = [this] (const juce::String& def)
        {
            auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("n", def); w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int res) { if (res == 1 && proc.savePreset (w->getTextEditorContents ("n"))) { refreshPresets(); toast ("Preset saved"); } }), true);
        };
        if (r == 7) openPicker (proc.lastMovable());
        else if (r == 1) { if (proc.currentPreset == "Default") askName ("My chain"); else if (proc.savePreset (proc.currentPreset)) toast ("Preset saved"); }
        else if (r == 2) askName (proc.currentPreset == "Default" ? "My chain" : proc.currentPreset + " 2");
        else if (r == 3) { proc.presetFolder().getChildFile (proc.currentPreset + ".donnierack").deleteFile(); proc.loadDefault(); refreshPresets(); toast ("Preset deleted"); }
        else if (r == 4) { proc.loadDefault(); refreshPresets(); }
        else if (r == 5) proc.presetFolder().startAsProcess();
        else if (r == 6) juce::URL ("https://www.angelcano.com").launchInDefaultBrowser();
        else if (r == 401) chooseCustomBg();
        else if (r == 402) clearCustomBg();
        else if (r >= 300 && r < 400) setSkin (r - 300, true);
        else if (r == 200) { if (onFitToggle) onFitToggle(); }
        else if (r > 100 && r < 300 && onScale) onScale ((float) (r - 100) / 100.f);
    });
}

void RackRoot::setSkin (int sNew, bool save)
{
    skin = juce::jlimit (0, 3, sNew); ui::uiSkin() = skin;
    for (auto* b : { &prev, &next, &ab, &more }) { if (skin) b->getProperties().set ("col", (juce::int64) accent().withAlpha (0.85f).getARGB()); else b->getProperties().remove ("col"); b->repaint(); }
    presets.setColour (juce::ComboBox::outlineColourId, skin ? accent().withAlpha (0.85f) : juce::Colour (0xff484d58));
    if (save) { configDir().createDirectory(); configDir().getChildFile ("skin.txt").replaceWithText (juce::String (skin)); }
    if (content) { rebuild(); for (auto* c : content->getChildren()) c->repaint(); }
    repaint();
}

void RackRoot::logoMenu()
{
    juce::PopupMenu m; m.addSectionHeader ("DONATELLO AUDIO RACK"); m.addItem (-1, "by Angel Cano", false);
    m.addSeparator(); m.addItem (1, juce::String::fromUTF8 ("Visit www.angelcano.com  ↗"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (logoArea().toNearestInt())), [] (int r) { if (r == 1) juce::URL ("https://www.angelcano.com").launchInDefaultBrowser(); });
}

void RackRoot::paintOverChildren (juce::Graphics& g)
{
    if (! skin || picker || eqWin) return;   // con una ventana abierta encima, los marcos de la cabecera no se dibujan sobre ella
    // brillo del color del skin alrededor de los botones de la cabecera
    for (juce::Component* c : { (juce::Component*) &presets, (juce::Component*) &prev, (juce::Component*) &next, (juce::Component*) &ab, (juce::Component*) &more })
    { juce::Path p; p.addRoundedRectangle (c->getBounds().toFloat().reduced (0.5f), 8); ui::glowStroke (g, p, accent().withAlpha (0.55f), 1.f, 5); }
}

void RackRoot::timerCallback()
{
    content->tick();
    if (toastUntil && juce::Time::getMillisecondCounter() > toastUntil) { toastUntil = 0; repaint(); }
    if (view.getViewPositionX() != lastVX) { lastVX = view.getViewPositionX(); repaint(); }
    if (animTarget >= 0)
    {
        const int x = view.getViewPositionX(), d = animTarget - x;
        if (std::abs (d) <= 2) { view.setViewPosition (animTarget, 0); animTarget = -1; } else view.setViewPosition (x + (int) std::round (d * 0.35), 0);
        repaint();
    }
}

// salta a un módulo (−1 = INPUT) y lo selecciona
void RackRoot::goTo (int pos)
{
    const auto n = (int) proc.getChain().size();
    if (pos < n && content->isPinned (pos)) { content->select (pos); repaint(); return; }
    if (pos >= n) return;
    const auto r = content->cardBounds (pos);
    if (r.isEmpty()) return;
    animTarget = juce::jlimit (0, juce::jmax (0, content->getWidth() - view.getViewWidth()), r.getCentreX() - view.getViewWidth() / 2);
    content->select (pos); repaint();
}
std::array<juce::Rectangle<float>, 3> RackRoot::navButtons() const { return {}; }
float RackRoot::navScale() const { return 1.f; }
juce::Rectangle<float> RackRoot::navFrame() const { return {}; }
void RackRoot::mouseMove (const juce::MouseEvent& e)
{
    if (logoArea().contains (e.position)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); return; }
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}
void RackRoot::mouseExit (const juce::MouseEvent&) {}
void RackRoot::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && ! logoArea().contains (e.position))
    {
        const int pos = content->insertPosForX (e.x - view.getX() + view.getViewPositionX());
        juce::PopupMenu m; m.addItem (1, "Add module here...");
        m.showMenuAsync (juce::PopupMenu::Options(), [this, pos] (int r) { if (r == 1) openPicker (pos); });
        return;
    }
    downView = view.getViewPositionX(); dragged = false; animTarget = -1;
    dragMode = logoArea().contains (e.position) ? 0 : 2;
}
void RackRoot::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (std::abs (e.getDistanceFromDragStartX()) > 4) dragged = true;
    if (dragMode == 2) view.setViewPosition (downView - e.getDistanceFromDragStartX(), 0);
}
void RackRoot::mouseUp (const juce::MouseEvent& e)
{
    if (dragged || e.mods.isPopupMenu()) return;
    if (logoArea().contains (e.position)) { logoMenu(); return; }
}
void RackRoot::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || logoArea().contains (e.position)) return;
    openPicker (content->insertPosForX (e.x - view.getX() + view.getViewPositionX()));
}
void RackRoot::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    // la rueda sobre el rack desplaza horizontalmente aquí mismo (sin reenviar al Viewport para evitar bucle infinito)
    if (inWheel) return;
    const juce::ScopedValueSetter<bool> guard (inWheel, true);
    if (view.getViewedComponent() != nullptr && view.getViewedComponent()->getWidth() > view.getViewWidth())
        view.setViewPosition (view.getViewPositionX() - juce::roundToInt ((std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 400), 0);
}

void RackRoot::resized()
{
    auto top = getLocalBounds().removeFromTop (76).reduced (22, 16);
    more.setBounds (top.removeFromRight (40)); top.removeFromRight (10);
    ab.setBounds (top.removeFromRight (76)); top.removeFromRight (10);
    next.setBounds (top.removeFromRight (34)); prev.setBounds (top.removeFromRight (34)); top.removeFromRight (10);
    presets.setBounds (top.removeFromRight (juce::jlimit (150, 260, getWidth() - 780)));
    if (picker) picker->setBounds (getLocalBounds());
    if (eqWin) eqWin->setBounds (getLocalBounds());
    rebuild();
}

void RackRoot::paintHeader (juce::Graphics& g)
{
    // Cabecera flotante sin barra opaca: el fondo completo brilla detrás de todo el encabezado en todos los skins
    const float dw = ui::font (30, true).getStringWidthFloat ("DONATELLO") + 2.2f * 8;
    const bool showSub = presets.getX() > (int) (96.f + dw + 190.f);

    // Filo especular fino en el borde superior de la ventana
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawHorizontalLine (0, 0.f, (float) getWidth());

    // Logo + título con sombra sutil para máxima nitidez sobre cualquier fondo personalizado
    g.setOpacity (1.0f);
    if (logo.isValid()) g.drawImage (logo, { 26, 16, 50, 43 }, juce::RectanglePlacement::centred);
    ui::spacedText (g, "DONATELLO", { 93, 19, 0, 42 }, 30, 2.2f, juce::Colours::black.withAlpha (0.65f), true);
    ui::spacedText (g, "DONATELLO", { 92, 18, 0, 42 }, 30, 2.2f, ui::text(), true);
    if (showSub)
    {
        ui::spacedText (g, "/   AUDIO RACK", { 93 + dw + 18, 21, 0, 40 }, 21, 2.4f, juce::Colours::black.withAlpha (0.55f));
        ui::spacedText (g, "/   AUDIO RACK", { 92 + dw + 18, 20, 0, 40 }, 21, 2.4f, ui::text().withAlpha (0.70f));
    }
}

void RackRoot::paint (juce::Graphics& g)
{
    const int sk = juce::jlimit (0, 3, skin);
    const bool hasCustom = customBg.isValid();
    // Fondo neutro gris oscuro (sirve de base limpia donde se difumina suavemente la imagen si la ventana es más ancha)
    const juce::Colour bgTop[4] = { juce::Colour (0xff121318), juce::Colour (0xff181522), juce::Colour (0xff151217), juce::Colour (0xff181410) };
    const juce::Colour bgBot[4] = { juce::Colour (0xff0a0b0e), juce::Colour (0xff0f0d16), juce::Colour (0xff0b090d), juce::Colour (0xff0e0b08) };
    const auto topC = hasCustom ? juce::Colour (0xff14151a) : bgTop[sk];
    const auto botC = hasCustom ? juce::Colour (0xff0b0c0f) : bgBot[sk];
    juce::ColourGradient bgG (topC, 0, 0, botC, 0, (float) getHeight(), false);
    g.setGradientFill (bgG);
    g.fillAll();

    // 1) Capa de fondo: NUNCA se estira ni deforma (proporción 1:1 siempre al 100% del alto).
    //    Si la ventana es más ancha que la imagen, los bordes izquierdo/derecho se difuminan suavemente al gris oscuro neutro.
    const auto& bgRaw  = hasCustom ? customBg : skinBg[sk];
    const auto& bgFade = hasCustom ? customBgFade : skinBgFade[sk];
    if (bgRaw.isValid() && bgOpacity > 0.005f)
    {
        const float W = (float) getWidth(), H = (float) getHeight();
        const float bw = (float) bgRaw.getWidth(), bh = (float) bgRaw.getHeight();
        const float natW = H * bw / juce::jmax (1.f, bh);
        const float dx = (W - natW) * 0.5f;
        const bool needsFade = (W > natW + 2.f) && bgFade.isValid();
        g.setOpacity (bgOpacity);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (needsFade ? bgFade : bgRaw, juce::Rectangle<float> (dx, 0.f, natW, H));

        // 1B) Capa de esquinas/marco fijo (izquierda en x=0, derecha en x=W; Kawaii incluye riel central + emblema kitsune)
        if (! hasCustom)
        {
            const float lw = skinLeft[sk].isValid()  ? (H * (float) skinLeft[sk].getWidth()  / juce::jmax (1.f, (float) skinLeft[sk].getHeight()))  : 0.f;
            const float rw = skinRight[sk].isValid() ? (H * (float) skinRight[sk].getWidth() / juce::jmax (1.f, (float) skinRight[sk].getHeight())) : 0.f;

            // En Kawaii, estira limpiamente el riel neón superior/inferior entre izquierda y derecha y centra el escudo Kitsune
            if (sk == 1 && kawaiiMid.isValid() && W > lw + rw - 8.f)
                g.drawImage (kawaiiMid, juce::Rectangle<float> (lw - 3.f, 0.f, juce::jmax (4.f, W - lw - rw + 6.f), H));

            if (skinLeft[sk].isValid())
                g.drawImage (skinLeft[sk], juce::Rectangle<float> (0.f, 0.f, lw, H));
            if (skinRight[sk].isValid())
                g.drawImage (skinRight[sk], juce::Rectangle<float> (W - rw, 0.f, rw, H));

            if (sk == 1 && kawaiiBadge.isValid())
            {
                const float badgeH = H * 0.220f;
                const float badgeW = badgeH * (float) kawaiiBadge.getWidth() / juce::jmax (1.f, (float) kawaiiBadge.getHeight());
                g.drawImage (kawaiiBadge, juce::Rectangle<float> (W * 0.5f - badgeW * 0.5f, 0.f, badgeW, badgeH));
            }
        }
        g.setOpacity (1.0f);
    }

    // 2) Velo suave solo arriba para que logo, título y controles de preset se lean siempre nítidos
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff07080c).withAlpha (0.58f), 0.f, 0.f,
                                                 juce::Colour (0xff07080c).withAlpha (0.0f), 0.f, 104.f, false));
        g.fillRect (0.f, 0.f, (float) getWidth(), 104.f);
    }

    paintHeader (g);

    // 3) Sombras flotantes en el piso debajo de cada módulo + halo suave de cristal + sombra 360° detrás de cada tarjeta
    {
        const int n = content->numCards();
        const int vx = view.getViewPositionX();

        for (int i = 0; i < n; ++i)
        {
            const int pos = i - 1;
            const auto cb = content->cardBounds (pos);
            if (cb.isEmpty()) continue;
            auto* cardPtr = content->cardAt (pos);
            const bool pinned = content->isPinned (pos);
            const float rx = (float) (pinned ? cb.getX() : (view.getX() + cb.getX() - vx));
            const float ry = (float) (pinned ? cb.getY() : (view.getY() + cb.getY()));
            const float rw = (float) cb.getWidth();
            const float rh = (float) cb.getHeight();
            const auto cardR = juce::Rectangle<float> (rx, ry, rw, rh).reduced (3.f);

            juce::Graphics::ScopedSaveState ss (g);
            if (! pinned) g.reduceClipRegion (view.getX() - 4, 78, view.getWidth() + 8, getHeight() - 78);

            // A) Sombra elíptica suave proyectada en el piso debajo del módulo flotante
            {
                juce::Graphics::ScopedSaveState fss (g);
                const float shCX = cardR.getCentreX();
                const float shCY = cardR.getBottom() + 34.f;
                const float radX = cardR.getWidth() * 0.52f;
                const float radY = 18.f;
                g.addTransform (juce::AffineTransform::scale (1.f, radY / juce::jmax (1.f, radX))
                                    .translated (shCX, shCY));
                juce::ColourGradient fg (juce::Colours::black.withAlpha (0.76f), 0.f, 0.f,
                                         juce::Colours::transparentBlack, radX, 0.f, true);
                fg.addColour (0.50, juce::Colours::black.withAlpha (0.38f));
                g.setGradientFill (fg);
                g.fillEllipse (-radX, -radX, radX * 2.f, radX * 2.f);
            }

            // A2) Sutil halo ambiental del color del módulo difuminado en la neblina del suelo (como la referencia Classic)
            if (cardPtr != nullptr && cardPtr->isOn())
            {
                juce::Graphics::ScopedSaveState gss (g);
                const auto modCol = sk == 0 ? juce::Colour (info (cardPtr->slot.type).colour) : accent();
                const float gCX = cardR.getCentreX();
                const float gCY = cardR.getBottom() + 26.f;
                const float radX = cardR.getWidth() * 0.44f;
                const float radY = 13.f;
                g.addTransform (juce::AffineTransform::scale (1.f, radY / juce::jmax (1.f, radX))
                                    .translated (gCX, gCY));
                juce::ColourGradient mg (modCol.withAlpha (sk == 0 ? 0.30f : 0.22f), 0.f, 0.f,
                                         modCol.withAlpha (0.0f), radX, 0.f, true);
                mg.addColour (0.45, modCol.withAlpha (sk == 0 ? 0.12f : 0.08f));
                g.setGradientFill (mg);
                g.fillEllipse (-radX, -radX, radX * 2.f, radX * 2.f);
            }

            // B) Sombra difusa 360° detrás de la tarjeta para profundidad real
            ui::cardShadow (g, cardR, 14.f);

            // C) Aura exterior sutil del color del módulo alrededor del borde de cristal (referencia Classic)
            if (sk == 0 && cardPtr != nullptr && cardPtr->isOn())
            {
                const auto modCol = juce::Colour (info (cardPtr->slot.type).colour);
                juce::Path p; p.addRoundedRectangle (cardR, 14.f);
                g.setColour (modCol.withAlpha (0.12f)); g.strokePath (p, juce::PathStrokeType (9.f));
                g.setColour (modCol.withAlpha (0.20f)); g.strokePath (p, juce::PathStrokeType (4.f));
            }
        }

        // Borde inferior discreto del chasis
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (getHeight() - 1, 0.f, (float) getWidth());

        // Si el rack excede el monitor (modo scroll), indicador ultra-sutil al borde inferior
        if (content->getWidth() > view.getViewWidth() + 2)
        {
            const float trackX = (float) view.getX() + 12.f;
            const float trackW = juce::jmax (40.f, (float) view.getWidth() - 24.f);
            const float ratio  = (float) view.getViewWidth() / (float) juce::jmax (1, content->getWidth());
            const float thumbW = juce::jmax (24.f, trackW * ratio);
            const float thumbX = trackX + (float) vx / (float) juce::jmax (1, content->getWidth()) * trackW;
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (trackX, (float) getHeight() - 8.f, trackW, 3.f, 1.5f);
            g.setColour (juce::Colours::white.withAlpha (0.34f));
            g.fillRoundedRectangle (thumbX, (float) getHeight() - 8.f, thumbW, 3.f, 1.5f);
        }
    }

    if (toastUntil)
    {
        const auto tr = juce::Rectangle<float> ((float) getWidth() / 2 - 170, 92, 340, 34); g.setColour (juce::Colour (0xe61c1f26)); g.fillRoundedRectangle (tr, 10);
        g.setColour (ui::text()); g.setFont (ui::font (14, true)); g.drawText (toastText, tr, juce::Justification::centred);
    }
}
