#include "PluginEditor.h"
#include "ui/SweetEQ.h"
#include "ui/Advanced.h"
using namespace rack;

juce::AudioProcessorEditor* DonatelloRackProcessor::createEditor() { return new DonatelloRackEditor (*this); }

// ------------------------------------------------------------ botón «+» y huecos para insertar
class AddButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick; bool small = false, compact = false;
    void paint (juce::Graphics& g) override
    {
        if (compact)
        {   // botón final compacto: círculo punteado con «+» (siempre visible, ocupa poco)
            const auto c = getLocalBounds().toFloat().withSizeKeepingCentre (38, 38);
            g.setColour (juce::Colours::white.withAlpha (hover ? 0.08f : 0.03f)); g.fillEllipse (c);
            juce::Path p; p.addEllipse (c); juce::Path d; const float dl[] = { 4, 4 }; juce::PathStrokeType (1.3f).createDashedStroke (d, p, dl, 2);
            g.setColour (juce::Colours::white.withAlpha (hover ? 0.7f : 0.4f)); g.fillPath (d);
            g.setColour (juce::Colours::white.withAlpha (hover ? 0.95f : 0.7f)); g.fillRect (c.getCentreX() - 8, c.getCentreY() - 0.9f, 16.f, 1.8f); g.fillRect (c.getCentreX() - 0.9f, c.getCentreY() - 8, 1.8f, 16.f);
            return;
        }
        auto r = getLocalBounds().toFloat().reduced (small ? 3.f : 6.f);
        if (small) { if (! hover) return; r = r.withSizeKeepingCentre (26, 26); g.setColour (juce::Colour (0xff22262d)); g.fillEllipse (r); g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawEllipse (r, 1.2f); }
        else
        {
            r = r.withSizeKeepingCentre (r.getWidth(), 120); g.setColour (juce::Colours::white.withAlpha (hover ? 0.07f : 0.03f)); g.fillRoundedRectangle (r, 14);
            juce::Path p; p.addRoundedRectangle (r, 14); juce::Path d; const float dl[] = { 6, 5 }; juce::PathStrokeType (1.4f).createDashedStroke (d, p, dl, 2);
            g.setColour (juce::Colours::white.withAlpha (hover ? 0.6f : 0.35f)); g.fillPath (d);
            g.setColour (ui::dim()); g.setFont (ui::font (12)); g.drawFittedText (juce::String::fromUTF8 ("Add\nmodule"), getLocalBounds().withTop ((int) r.getBottom() + 8).withHeight (34), juce::Justification::centredTop, 2);
        }
        const auto c = r.getCentre(); const float s = small ? 6.f : 14.f; g.setColour (juce::Colours::white.withAlpha (hover || ! small ? 0.95f : 0.5f));
        g.fillRoundedRectangle (c.x - s, c.y - 1.2f, s * 2, 2.4f, 1.2f); g.fillRoundedRectangle (c.x - 1.2f, c.y - s, 2.4f, s * 2, 1.2f);
    }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    bool hover = false;
};

// ------------------------------------------------------------ contenido del rack (desplazable)
class RackContent : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    RackContent (DonatelloRackProcessor& p, RackRoot& e) : proc (p), ed (e) {}
    void rebuild (int h)
    {
        cards.clear(); gaps.clear(); add.reset(); cardH = h - kTop;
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
        for (size_t i = 0; i + 2 < cards.size(); ++i) { auto g = std::make_unique<AddButton>(); g->small = true; const int pos = (int) i; g->onClick = [this, pos] { ed.openPicker (pos); }; addAndMakeVisible (*g); gaps.push_back (std::move (g)); }
        add = std::make_unique<AddButton>(); add->compact = true; add->setTooltip (juce::String::fromUTF8 ("Add module")); add->onClick = [this] { ed.openPicker (proc.lastMovable()); }; addAndMakeVisible (*add);
        layout();
    }
    void layout()
    {
        // INPUT y OUTPUT viven fijos en RackRoot (siempre a la vista); aquí solo se desplazan los módulos del medio
        if (! add) return; int x = 8;
        if (! gaps.empty()) { gaps[0]->setBounds (x, kTop + cardH / 2 - 40, 26, 80); x += 26; }
        for (size_t i = 1; i + 1 < cards.size(); ++i)
        {
            const int w = info (cards[i]->slot.type).width; cards[i]->setBounds (x, kTop, w, cardH); x += w;
            if (i < gaps.size()) { gaps[i]->setBounds (x, kTop + cardH / 2 - 40, 26, 80); x += 26; }
        }
        add->setBounds (x + 2, kTop + cardH / 2 - 30, 46, 60); x += 52;
        if (ed.skin && ed.skDeco[ed.skin].isValid()) x += juce::roundToInt ((float) (cardH + kTop) * (float) ed.skDeco[ed.skin].getWidth() / (float) ed.skDeco[ed.skin].getHeight()) + 8;   // hueco final: la ilustración del skin se ve al llegar al final
        setSize (x, cardH + kTop);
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
    static constexpr int kTop = 16;   // franja libre sobre las tarjetas: la mano arrastra el rack desde ahí
    // navegación: posición de una tarjeta (−1 = INPUT) y selección
    juce::Rectangle<int> cardBounds (int pos) const { const size_t i = (size_t) (pos + 1); return i < cards.size() ? cards[i]->getBounds() : juce::Rectangle<int>(); }
    juce::Rectangle<int> addBounds() const { return add ? add->getBounds() : juce::Rectangle<int>(); }
    void select (int pos) { ed.selected = pos; for (auto& k : cards) { k->selected = k->position == pos; k->repaint(); } }
    // ---- reordenar arrastrando
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("move:"); }
    int dropIndex (int x) const
    {
        int idx = 0; for (size_t i = 1; i + 1 < cards.size(); ++i) if (x > cards[i]->getBounds().getCentreX()) idx = (int) i; return idx;   // posición en la cadena tras la que se inserta
    }
    void itemDragMove (const SourceDetails& d) override { dragging = true; lastDrag = d.localPosition.toInt(); marker = dropIndex (d.localPosition.x); repaint(); if (! isTimerRunning()) startTimerHz (60); }
    void itemDragExit (const SourceDetails&) override { dragging = false; stopTimer(); marker = -1; repaint(); }
    // al arrastrar cerca de un borde, el rack se desplaza solo (así se llega al principio o al final aunque no se vean)
    void timerCallback() override
    {
        auto* v = findParentComponentOfClass<juce::Viewport>(); if (! dragging || v == nullptr || ! ed.isDragAndDropActive()) { dragging = false; stopTimer(); return; }
        const int vx = lastDrag.x - v->getViewPositionX(), vw = v->getViewWidth(), edge = 140;
        int dx = 0; if (vx < edge) dx = -juce::jmax (4, (edge - vx) / 4); else if (vx > vw - edge) dx = juce::jmax (4, (vx - (vw - edge)) / 4);
        if (dx == 0) return; const int before = v->getViewPositionX(); v->setViewPosition (before + dx, 0); const int moved = v->getViewPositionX() - before;
        if (moved != 0) { lastDrag.x += moved; marker = dropIndex ((float) lastDrag.x); repaint(); }
    }
    void itemDropped (const SourceDetails& d) override
    {
        const int from = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue(); int to = dropIndex (d.localPosition.x);
        if (to > from) to -= 0; else to = to;   // dropIndex devuelve el número de módulos antes del punto de inserción
        int target = to; if (target > from) target -= 1; target = juce::jmax (0, target);
        dragging = false; stopTimer(); marker = -1; repaint(); if (target != from) proc.moveModule (from, target);
    }
    // fondo del rack: la mano también desplaza
    void mouseMove (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { panView = v->getViewPositionX(); panX = e.getScreenX(); } }
    void mouseDrag (const juce::MouseEvent& e) override { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { const float sc = juce::Component::getApproximateScaleFactorForComponent (this); v->setViewPosition (panView - juce::roundToInt ((float) (e.getScreenX() - panX) / juce::jmax (0.1f, sc)), 0); } }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (marker < 0) return; const auto& c = cards[(size_t) marker]; const float x = marker == 0 ? 8.f : (float) c->getRight() + 13;
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (x - 2, (float) kTop + 10, 4, (float) cardH - 20, 2);
    }
private:
    DonatelloRackProcessor& proc; RackRoot& ed; std::vector<std::unique_ptr<ui::ModuleCard>> cards; std::vector<std::unique_ptr<AddButton>> gaps; std::unique_ptr<AddButton> add; int cardH = 500, marker = -1, panView = 0, panX = 0; bool dragging = false; juce::Point<int> lastDrag;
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
// imagen con los bordes izquierdo / derecho fundidos a transparente (se calcula una vez)
static juce::Image fadeEdges (const juce::Image& src, float left, float right)
{
    if (! src.isValid()) return {};
    auto im = src.convertedToFormat (juce::Image::ARGB).createCopy(); juce::Image::BitmapData bd (im, juce::Image::BitmapData::readWrite);
    const int w = im.getWidth();
    for (int x = 0; x < w; ++x)
    {
        const float u = (x + 0.5f) / (float) w; float a = 1;
        if (left > 0) a = juce::jmin (a, u / left); if (right > 0) a = juce::jmin (a, (1 - u) / right);
        a = juce::jlimit (0.f, 1.f, a); a = a * a * (3 - 2 * a); if (a >= 1) continue;
        for (int y = 0; y < im.getHeight(); ++y) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (a));
    }
    return im;
}
RackRoot::RackRoot (DonatelloRackProcessor& p) : proc (p)
{
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    statue = juce::ImageCache::getFromMemory (BinaryData::header_jpg, BinaryData::header_jpgSize).createCopy(); statue.desaturate();
    {
        auto img = [] (const char* name) { int sz = 0; const auto* d = BinaryData::getNamedResource (name, sz); return d ? juce::ImageCache::getFromMemory (d, sz) : juce::Image(); };
        const char* nm[4] = { "", "kawaii", "rock", "epic" };
        for (int k = 1; k < 4; ++k)
        {
            const juce::String n (nm[k]);
            skHdr[k] = fadeEdges (img (("skin_" + n + "_hdr_jpg").toRawUTF8()), 0, 0.06f); skHdr2[k] = img (("skin_" + n + "_hdr2_jpg").toRawUTF8());
            skFlow[k] = fadeEdges (img (("skin_" + n + "_flow_jpg").toRawUTF8()), 0.35f, 0); skDeco[k] = fadeEdges (img (("skin_" + n + "_deco_jpg").toRawUTF8()), 0.45f, 0);
        }
    }
    setLookAndFeel (&look);
    content = std::make_unique<RackContent> (proc, *this);
    view.setViewedComponent (content.get(), false); view.setScrollBarsShown (false, true, false, true); view.setScrollBarThickness (8); addAndMakeVisible (view);
    view.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId, juce::Colours::white.withAlpha (0.25f));
    for (auto* b : { &prev, &next, &ab, &more }) { addAndMakeVisible (b); b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17191e)); }
    addAndMakeVisible (presets); presets.setTextWhenNothingSelected ("Default");
    presets.onChange = [this] { const auto n = presets.getText(); if (n.isNotEmpty() && n != proc.currentPreset) { proc.loadPreset (n); toast ("Preset: " + n); } };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    ab.onClick = [this] { proc.toggleAB(); ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B"); toast (proc.abIsB ? "Comparing: B" : "Comparing: A"); };
    ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B");
    more.onClick = [this] { presetMenu(); };
    proc.apvts.state.addListener (this);
    setSkin (proc.presetFolder().getParentDirectory().getChildFile ("skin.txt").loadFileAsString().trim().getIntValue(), false);
    refreshPresets(); rebuild(); startTimerHz (30);
}
RackRoot::~RackRoot() { proc.apvts.state.removeListener (this); setLookAndFeel (nullptr); }

void RackRoot::rebuild()
{
    const int x = view.getViewPositionX(); content->rebuild (view.getHeight() - 14); view.setViewPosition (x, 0);
    const int kTop = RackContent::kTop, h = view.getHeight() - 14 - kTop;
    content->pin ({ 8, view.getY() + kTop, info (Type::Input).width, h }, { getWidth() - info (Type::Output).width - 8, view.getY() + kTop, info (Type::Output).width, h });
    if (picker) picker->toFront (true); if (eqWin) eqWin->toFront (true);
    if (onIdealWidth) onIdealWidth (8 + info (Type::Input).width + 4 + content->getWidth() + info (Type::Output).width + 12);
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
    juce::PopupMenu m; m.addItem (1, "Save preset"); m.addItem (2, juce::String::fromUTF8 ("Save as…")); m.addItem (3, "Delete this preset", proc.currentPreset != "Default");
    m.addSeparator(); m.addItem (4, "Reset rack (INPUT only)"); m.addItem (5, "Open presets folder");
    juce::PopupMenu sz; for (int k : { 60, 72, 85, 100, 125, 150 }) sz.addItem (100 + k, juce::String (k) + " %"); sz.addSeparator(); sz.addItem (200, juce::String::fromUTF8 ("Auto-fit window (show all modules)"), true, fitOn); m.addSeparator(); m.addSubMenu (juce::String::fromUTF8 ("Window size"), sz);
    juce::PopupMenu sk; sk.addItem (300, juce::String::fromUTF8 ("Classic"), true, skin == 0); sk.addItem (301, "Kawaii", true, skin == 1); sk.addItem (302, "Rock", true, skin == 2); sk.addItem (303, juce::String::fromUTF8 ("Epic"), true, skin == 3); m.addSubMenu ("Skin", sk);
    m.addSeparator(); m.addItem (6, "www.angelcano.com");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [this] (int r)
    {
        auto askName = [this] (const juce::String& def)
        {
            auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("n", def); w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int res) { if (res == 1 && proc.savePreset (w->getTextEditorContents ("n"))) { refreshPresets(); toast ("Preset saved"); } }), true);
        };
        if (r == 1) { if (proc.currentPreset == "Default") askName ("My chain"); else if (proc.savePreset (proc.currentPreset)) toast ("Preset saved"); }
        else if (r == 2) askName (proc.currentPreset == "Default" ? "My chain" : proc.currentPreset + " 2");
        else if (r == 3) { proc.presetFolder().getChildFile (proc.currentPreset + ".donnierack").deleteFile(); proc.loadDefault(); refreshPresets(); toast ("Preset deleted"); }
        else if (r == 4) { proc.loadDefault(); refreshPresets(); }
        else if (r == 5) proc.presetFolder().startAsProcess();
        else if (r == 6) juce::URL ("https://www.angelcano.com").launchInDefaultBrowser();
        else if (r >= 300) setSkin (r - 300, true);
        else if (r == 200) { if (onFitToggle) onFitToggle(); }
        else if (r > 100 && onScale) onScale ((float) (r - 100) / 100.f);
    });
}

void RackRoot::setSkin (int sNew, bool save)
{
    skin = juce::jlimit (0, 3, sNew); ui::uiSkin() = skin; if (content) { content->layout(); for (auto* c : content->getChildren()) c->repaint(); }
    for (auto* b : { &prev, &next, &ab, &more }) { if (skin) b->getProperties().set ("col", (juce::int64) accent().withAlpha (0.85f).getARGB()); else b->getProperties().remove ("col"); b->repaint(); }
    presets.setColour (juce::ComboBox::outlineColourId, skin ? accent().withAlpha (0.85f) : juce::Colour (0xff3b3f47));
    if (save) { auto f = proc.presetFolder().getParentDirectory().getChildFile ("skin.txt"); f.replaceWithText (juce::String (skin)); }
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
    static int k = 0; if (++k % 6 == 0 || view.getViewPositionX() != lastVX) { lastVX = view.getViewPositionX(); repaint (flowArea()); }
    // desplazamiento suave al saltar a un módulo
    if (animTarget >= 0)
    {
        const int x = view.getViewPositionX(), d = animTarget - x;
        if (std::abs (d) <= 2) { view.setViewPosition (animTarget, 0); animTarget = -1; } else view.setViewPosition (x + (int) std::round (d * 0.35), 0);
        repaint (flowArea());
    }
}

// salta a un módulo (−1 = INPUT, n = botón de añadir al final) y lo selecciona
void RackRoot::goTo (int pos)
{
    const auto n = (int) proc.getChain().size();
    if (pos < n && content->isPinned (pos)) { content->select (pos); repaint(); return; }   // INPUT / OUTPUT siempre están a la vista
    const auto r = pos >= n ? content->addBounds() : content->cardBounds (pos);
    if (r.isEmpty()) return;
    animTarget = juce::jlimit (0, juce::jmax (0, content->getWidth() - view.getViewWidth()), r.getCentreX() - view.getViewWidth() / 2);
    if (pos < n) { content->select (pos); repaint(); }
}
std::array<juce::Rectangle<float>, 3> RackRoot::navButtons() const
{
    const auto f = flowArea().toFloat(); const float s = 36, cy = f.getCentreY();
    return { juce::Rectangle<float> (s, s).withCentre ({ f.getX() + 30, cy }), juce::Rectangle<float> (s, s).withCentre ({ f.getRight() - 72, cy }), juce::Rectangle<float> (s, s).withCentre ({ f.getRight() - 30, cy }) };
}
float RackRoot::navScale() const { return navMid().getWidth() / (float) juce::jmax (1, content->getWidth()); }
juce::Rectangle<float> RackRoot::navFrame() const
{
    const auto m = navMid(); const float sc = navScale();
    return { m.getX() + (float) view.getViewPositionX() * sc, m.getY() - 4, juce::jmax (12.f, (float) view.getViewWidth() * sc), m.getHeight() + 8 };
}
void RackRoot::mouseMove (const juce::MouseEvent& e)
{
    if (logoArea().contains (e.position)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); return; }
    int h = -1; auto nb = navButtons(); for (int i = 0; i < 3; ++i) if (nb[(size_t) i].contains (e.position)) h = i;
    if (h != hoverNav) { hoverNav = h; repaint (flowArea()); }
    const bool onStrip = e.position.y > 80 && e.position.y < (float) view.getY() + 2;
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : navMap().expanded (0, 8).contains (e.position) ? juce::MouseCursor::DraggingHandCursor : onStrip ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}
void RackRoot::mouseExit (const juce::MouseEvent&) { hoverNav = -1; repaint (flowArea()); }
void RackRoot::mouseDown (const juce::MouseEvent& e)
{
    downView = view.getViewPositionX(); dragged = false; animTarget = -1; dragMode = 0;
    if (navMap().expanded (0, 8).contains (e.position) && ! navMid().expanded (0, 8).contains (e.position))   // extremos: INPUT / OUTPUT fijos
    { goTo (e.position.x < navMid().getX() ? -1 : (int) proc.getChain().size() - 1); return; }
    if (navMap().expanded (0, 8).contains (e.position))
    {
        // clic en el mapa: si es dentro del marco se arrastra el marco; si es fuera, el marco salta ahí (centrado)
        const auto fr = navFrame(); dragMode = 1;
        if (fr.contains (e.position)) navGrab = e.position.x - fr.getX();
        else { navGrab = fr.getWidth() / 2; view.setViewPosition (juce::roundToInt ((e.position.x - navGrab - navMid().getX()) / navScale()), 0); repaint (flowArea()); }
    }
    else if (e.position.y > 80 && e.position.y < (float) view.getY() + 2) dragMode = 2;
}
void RackRoot::mouseDrag (const juce::MouseEvent& e)
{
    if (std::abs (e.getDistanceFromDragStartX()) > 4) dragged = true;
    if (dragMode == 1) { view.setViewPosition (juce::roundToInt ((e.position.x - navGrab - navMid().getX()) / navScale()), 0); repaint (flowArea()); }
    else if (dragMode == 2) view.setViewPosition (downView - e.getDistanceFromDragStartX(), 0);
}
void RackRoot::mouseUp (const juce::MouseEvent& e)
{
    if (dragged || dragMode == 1) return;
    if (logoArea().contains (e.position)) { logoMenu(); return; }
    auto nb = navButtons();
    if (nb[0].contains (e.position)) { goTo (-1); return; }
    if (nb[1].contains (e.position)) { goTo ((int) proc.getChain().size()); return; }
    if (nb[2].contains (e.position)) { openPicker ((int) proc.getChain().size()); return; }
}
void RackRoot::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (flowArea().contains (e.getPosition())) { view.setViewPosition (view.getViewPositionX() - juce::roundToInt ((w.deltaX + w.deltaY) * 600), 0); repaint (flowArea()); return; }
    // la rueda sobre los módulos desplaza el rack aquí mismo. Antes se reenviaba al Viewport, y cuando no había nada que desplazar
    // (todo cabe en la ventana) el Viewport la devolvía al rack → bucle infinito → el DAW se cerraba. Ya no se reenvía.
    if (inWheel) return;
    const juce::ScopedValueSetter<bool> guard (inWheel, true);
    if (view.getBounds().contains (e.getPosition()) && view.getViewedComponent() != nullptr && view.getViewedComponent()->getWidth() > view.getViewWidth())
        view.setViewPosition (view.getViewPositionX() - juce::roundToInt ((std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 400), 0);
}

void RackRoot::resized()
{
    auto top = getLocalBounds().removeFromTop (84).reduced (24, 20);
    more.setBounds (top.removeFromRight (44)); top.removeFromRight (16); ab.setBounds (top.removeFromRight (84)); top.removeFromRight (16);
    next.setBounds (top.removeFromRight (40)); prev.setBounds (top.removeFromRight (40)); top.removeFromRight (12); presets.setBounds (top.removeFromRight (juce::jlimit (150, 280, getWidth() - 780)));
    const int inW = info (Type::Input).width, outW = info (Type::Output).width;
    view.setBounds (8 + inW + 4, 82, juce::jmax (120, getWidth() - (8 + inW + 4) - (outW + 12)), getHeight() - 82 - 86);
    if (picker) picker->setBounds (getLocalBounds());
    if (eqWin) eqWin->setBounds (getLocalBounds());
    rebuild();
}

void RackRoot::paintHeader (juce::Graphics& g)
{
    auto hdr = juce::Rectangle<float> (12, 10, (float) getWidth() - 24, 70);
    if (skin == 0)
    {
    // cabecera: logo, nombre y la estatua en tonos grises fundida con el fondo
        auto hdr = juce::Rectangle<float> (12, 10, (float) getWidth() - 24, 70);
        { juce::ColourGradient hg (juce::Colour (0xff23252a), 0, hdr.getY(), juce::Colour (0xff17181c), 0, hdr.getBottom(), false); g.setGradientFill (hg); g.fillRoundedRectangle (hdr, 14); }
        if (statue.isValid())
        {
            // la estatua se dibuja en franjas verticales con opacidad variable: se funde con el fondo por ambos lados
            g.saveState(); juce::Path clip; clip.addRoundedRectangle (hdr, 14); g.reduceClipRegion (clip);
            const float iw = juce::jmin (620.f, hdr.getWidth() * 0.42f), ix = hdr.getX() + hdr.getWidth() * 0.30f, ih = iw * (float) statue.getHeight() / (float) statue.getWidth(), iy = hdr.getCentreY() - ih * 0.55f;
            const int slices = 64; const float sw = iw / slices, srcW = (float) statue.getWidth() / slices;
            for (int k = 0; k < slices; ++k)
            {
                const float t = (k + 0.5f) / slices, a = std::pow (std::sin (juce::MathConstants<float>::pi * t), 1.3f) * 0.62f;
                g.setOpacity (a); g.drawImage (statue, juce::roundToInt (ix + k * sw), juce::roundToInt (iy), juce::roundToInt (sw + 1), juce::roundToInt (ih), juce::roundToInt (k * srcW), 0, juce::roundToInt (srcW + 1), statue.getHeight());
            }
            g.restoreState(); g.setOpacity (1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (hdr, 14, 1);
        g.setOpacity (1.0f); if (logo.isValid()) g.drawImage (logo, { 34, 24, 50, 43 }, juce::RectanglePlacement::centred);
        ui::spacedText (g, "DONATELLO", { 100, 26, 0, 42 }, 30, 2.2f, ui::text(), true);
        { const float dw = ui::font (30, true).getStringWidthFloat ("DONATELLO") + 2.2f * 8; ui::spacedText (g, "/   AUDIO RACK", { 100 + dw + 18, 28, 0, 40 }, 21, 2.4f, ui::dim()); }
    }
    else
    {
        // la ilustración del skin: parte izquierda nítida (logo + arte) y el resto con la continuación difuminada detrás de los botones
        const auto acc = accent(); juce::Path shape; shape.addRoundedRectangle (hdr, 14);
        g.saveState(); g.reduceClipRegion (shape);
        if (skHdr2[skin].isValid()) g.drawImage (skHdr2[skin], hdr, juce::RectanglePlacement::stretchToFit);
        if (const auto& im = skHdr[skin]; im.isValid())
        {
            const float iw = hdr.getHeight() * (float) im.getWidth() / (float) im.getHeight();
            g.drawImage (im, { hdr.getX(), hdr.getY(), iw, hdr.getHeight() });
            g.setOpacity (1.f);
        }
        g.restoreState();
        ui::glowStroke (g, shape, acc.withAlpha (0.85f), 1.2f, 8);
    }
}

void RackRoot::paint (juce::Graphics& g)
{
    const juce::Colour bgTop[4] = { juce::Colour (0xff1b1d21), juce::Colour (0xff1c1b25), juce::Colour (0xff141416), juce::Colour (0xff1c1813) }, bgBot[4] = { juce::Colour (0xff0e0f11), juce::Colour (0xff16151c), juce::Colour (0xff0b0b0c), juce::Colour (0xff100c08) };
    juce::ColourGradient bgG (bgTop[skin], 0, 0, bgBot[skin], 0, (float) getHeight(), false); g.setGradientFill (bgG); g.fillAll();
    // ilustración del skin a la derecha del rack (queda detrás de los módulos)
    if (skin && skDeco[skin].isValid())
    {
        const auto& im = skDeco[skin]; const auto vb = view.getBounds().toFloat(); const float ih = vb.getHeight(), iw = ih * (float) im.getWidth() / (float) im.getHeight(), x0 = vb.getRight() - iw;
        g.drawImage (im, { x0, vb.getY(), iw, ih });
        g.setOpacity (1.f);
    }
    paintHeader (g);
    // flujo de señal: navegación rápida (clic = ir al módulo · arrastrar o rueda = desplazar si no caben)
    const auto fa = flowArea().toFloat(); g.setColour (skin == 1 ? juce::Colour (0xff4b3e63) : skin == 2 ? juce::Colour (0xff2c2a2f) : skin == 3 ? juce::Colour (0xff2b2624) : juce::Colour (0xff1a1c20)); g.fillRoundedRectangle (fa, 14);
    if (skin && skFlow[skin].isValid())
    {
        const auto& im = skFlow[skin]; const float iw = fa.getHeight() * (float) im.getWidth() / (float) im.getHeight(), x0 = fa.getRight() - iw;
        g.saveState(); juce::Path cl; cl.addRoundedRectangle (fa, 14); g.reduceClipRegion (cl);
        g.drawImage (im, { x0, fa.getY(), iw, fa.getHeight() });
        g.restoreState(); g.setOpacity (1.f);
    }
    g.setColour (skin ? accent().withAlpha (0.35f) : juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (fa, 14, 1);
    // ---- navegador: mapa de todos los módulos (ancho real a escala) y el marco de lo que se ve ahora
    {
        const auto m = navMid(); const float sc = navScale();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (navMap().expanded (4, 2), 8);
        auto ch = proc.getChain(); std::vector<Slot> all { { Type::Input, 0 } }; all.insert (all.end(), ch.begin(), ch.end());
        for (size_t i = 0; i < all.size(); ++i)
        {
            const int pos = (int) i - 1; const auto cb = content->cardBounds (pos); if (cb.isEmpty()) continue;
            const auto& T = info (all[i].type); const auto c = juce::Colour (T.colour); bool on = true;
            if (all[i].type != Type::Input) if (auto* pp = proc.param (all[i].type, all[i].inst, "on")) on = pp->getValue() > 0.5f;
            const bool pinned = content->isPinned (pos); const auto nm = navMap();
            const juce::Rectangle<float> r = pinned ? (pos < 0 ? nm.withWidth (navPinW()) : nm.withLeft (nm.getRight() - navPinW())).reduced (1, 0)
                                                    : juce::Rectangle<float> (m.getX() + (float) cb.getX() * sc + 1, m.getY(), juce::jmax (3.f, (float) cb.getWidth() * sc - 2), m.getHeight());
            g.setColour (c.withAlpha (on ? 0.30f : 0.10f)); g.fillRoundedRectangle (r, 4);
            g.setColour (c.withAlpha (pos == selected ? 1.f : on ? 0.65f : 0.3f)); g.drawRoundedRectangle (r, 4, pos == selected ? 1.8f : 1.f);
            g.fillRect (r.getX() + 3, r.getY() + 3, r.getWidth() - 6, 2.5f);
            if (r.getWidth() > 26)
            { g.setColour (on ? ui::text() : ui::dim()); g.setFont (ui::font (juce::jlimit (8.f, 11.5f, r.getWidth() / 9.f), true)); g.drawFittedText (T.name, r.reduced (3, 4).withTrimmedTop (3).toNearestInt(), juce::Justification::centred, 2, 0.7f); }
        }
        if (const auto ab = content->addBounds(); ! ab.isEmpty())
        { const juce::Rectangle<float> r (m.getX() + (float) ab.getX() * sc + 1, m.getY() + 4, juce::jmax (3.f, (float) ab.getWidth() * sc - 2), m.getHeight() - 8);
          g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (r, 4, 1); }
        // marco de la vista (arrástralo; clic fuera = saltar ahí)
        const auto fr = navFrame(); const auto acc = skin ? accent() : juce::Colours::white;
        g.setColour (acc.withAlpha (0.08f)); g.fillRoundedRectangle (fr, 6);
        juce::Path fp; fp.addRoundedRectangle (fr, 6); ui::glowStroke (g, fp, acc.withAlpha (0.95f), 1.8f, 8);
        // botones: inicio · final · añadir
        auto nb = navButtons();
        for (int i = 0; i < 3; ++i)
        {
            const auto r = nb[(size_t) i]; const bool h = hoverNav == i; const auto c = r.getCentre();
            if (i == 2) { juce::Path pp; pp.addEllipse (r); ui::glowStroke (g, pp, juce::Colour (0xff8b5cf6).withAlpha (h ? 1.f : 0.75f), 1.6f, h ? 12 : 6); g.setColour (juce::Colour (0xff8b5cf6).withAlpha (h ? 0.32f : 0.16f)); g.fillEllipse (r); }
            else { g.setColour (juce::Colour (h ? 0xff34373e : 0xff23262c)); g.fillRoundedRectangle (r, 9); g.setColour (juce::Colours::white.withAlpha (h ? 0.35f : 0.14f)); g.drawRoundedRectangle (r, 9, 1); }
            g.setColour (h ? juce::Colours::white : ui::text().withAlpha (0.9f));
            if (i == 2) { g.drawLine (c.x - 8, c.y, c.x + 8, c.y, 2.2f); g.drawLine (c.x, c.y - 8, c.x, c.y + 8, 2.2f); }
            else { const float d = i == 0 ? -1.f : 1.f; juce::Path ar; ar.startNewSubPath (c.x - 4 * d, c.y - 6); ar.lineTo (c.x + 3 * d, c.y); ar.lineTo (c.x - 4 * d, c.y + 6); g.strokePath (ar, juce::PathStrokeType (2.f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded)); g.drawLine (c.x + 6 * d, c.y - 7, c.x + 6 * d, c.y + 7, 2.f); }
        }
    }
    if (toastUntil)
    {
        const auto tr = juce::Rectangle<float> ((float) getWidth() / 2 - 170, 96, 340, 34); g.setColour (juce::Colour (0xff22252b)); g.fillRoundedRectangle (tr, 10);
        g.setColour (ui::text()); g.setFont (ui::font (14, true)); g.drawText (toastText, tr, juce::Justification::centred);
    }
}
