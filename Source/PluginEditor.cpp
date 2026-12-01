#include "PluginEditor.h"
using namespace rack;

juce::AudioProcessorEditor* DonatelloRackProcessor::createEditor() { return new DonatelloRackEditor (*this); }

// ------------------------------------------------------------ botón «+» y huecos para insertar
class AddButton : public juce::Component
{
public:
    std::function<void()> onClick; bool small = false;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (small ? 3.f : 6.f);
        if (small) { if (! hover) return; r = r.withSizeKeepingCentre (26, 26); g.setColour (juce::Colour (0xff22262d)); g.fillEllipse (r); g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawEllipse (r, 1.2f); }
        else
        {
            r = r.withSizeKeepingCentre (r.getWidth(), 120); g.setColour (juce::Colours::white.withAlpha (hover ? 0.07f : 0.03f)); g.fillRoundedRectangle (r, 14);
            juce::Path p; p.addRoundedRectangle (r, 14); juce::Path d; const float dl[] = { 6, 5 }; juce::PathStrokeType (1.4f).createDashedStroke (d, p, dl, 2);
            g.setColour (juce::Colours::white.withAlpha (hover ? 0.6f : 0.35f)); g.fillPath (d);
            g.setColour (ui::dim()); g.setFont (ui::font (12)); g.drawFittedText (juce::String::fromUTF8 ("Añadir\nmódulo"), getLocalBounds().withTop ((int) r.getBottom() + 8).withHeight (34), juce::Justification::centredTop, 2);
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
class RackContent : public juce::Component, public juce::DragAndDropTarget
{
public:
    RackContent (DonatelloRackProcessor& p, RackRoot& e) : proc (p), ed (e) {}
    void rebuild (int h)
    {
        cards.clear(); gaps.clear(); add.reset(); cardH = h;
        auto ch = proc.getChain(); std::map<int, int> count; for (auto& s : ch) count[(int) s.type]++;
        cards.push_back (ui::makeCard (proc, { Type::Input, 0 }, -1));
        for (int i = 0; i < (int) ch.size(); ++i) if (auto c = ui::makeCard (proc, ch[(size_t) i], i)) { c->instCount = count[(int) ch[(size_t) i].type]; cards.push_back (std::move (c)); }
        for (auto& c : cards)
        {
            addAndMakeVisible (*c);
            c->onAction = [this] (int pos, const juce::String& a) { if (a == "dup" && ! proc.duplicateModule (pos)) ed.toast (juce::String::fromUTF8 ("Máximo 4 copias de cada módulo")); if (a == "del") proc.removeModule (pos); };
            c->selected = c->position == ed.selected; c->onSelect = [this] (ui::ModuleCard& card) { ed.selected = card.position; for (auto& k : cards) { k->selected = k.get() == &card; k->repaint(); } ed.repaint(); };
            c->onDragStart = [this] (ui::ModuleCard& card, const juce::MouseEvent&) { ed.startDragging ("move:" + juce::String (card.position), &card, juce::ScaledImage (card.createComponentSnapshot (card.getLocalBounds(), true, 0.6f)), true); };
        }
        for (size_t i = 0; i + 1 < cards.size(); ++i) { auto g = std::make_unique<AddButton>(); g->small = true; const int pos = (int) i; g->onClick = [this, pos] { ed.openPicker (pos); }; addAndMakeVisible (*g); gaps.push_back (std::move (g)); }
        add = std::make_unique<AddButton>(); add->onClick = [this, n = (int) ch.size()] { ed.openPicker (n); }; addAndMakeVisible (*add);
        layout();
    }
    void layout()
    {
        int x = 12;
        for (size_t i = 0; i < cards.size(); ++i)
        {
            const int w = info (cards[i]->slot.type).width; cards[i]->setBounds (x, 0, w, cardH); x += w;
            if (i < gaps.size()) { gaps[i]->setBounds (x, cardH / 2 - 40, 26, 80); x += 26; }
        }
        add->setBounds (x + 6, 0, 104, cardH); x += 120;
        setSize (x, cardH);
    }
    void tick() { for (auto& c : cards) c->tick(); }
    // ---- reordenar arrastrando
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("move:"); }
    int dropIndex (int x) const
    {
        int idx = 0; for (size_t i = 1; i < cards.size(); ++i) if (x > cards[i]->getBounds().getCentreX()) idx = (int) i; return idx;   // posición en la cadena tras la que se inserta
    }
    void itemDragMove (const SourceDetails& d) override { marker = dropIndex (d.localPosition.x); repaint(); }
    void itemDragExit (const SourceDetails&) override { marker = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        const int from = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue(); int to = dropIndex (d.localPosition.x);
        if (to > from) to -= 0; else to = to;   // dropIndex devuelve el número de módulos antes del punto de inserción
        int target = to; if (target > from) target -= 1; target = juce::jmax (0, target);
        marker = -1; repaint(); if (target != from) proc.moveModule (from, target);
    }
    // fondo del rack: la mano también desplaza
    void mouseMove (const juce::MouseEvent&) override { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void mouseDown (const juce::MouseEvent& e) override { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { panView = v->getViewPositionX(); panX = e.getScreenX(); } }
    void mouseDrag (const juce::MouseEvent& e) override { if (auto* v = findParentComponentOfClass<juce::Viewport>()) { const float sc = juce::Component::getApproximateScaleFactorForComponent (this); v->setViewPosition (panView - juce::roundToInt ((float) (e.getScreenX() - panX) / juce::jmax (0.1f, sc)), 0); } }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (marker < 0) return; const auto& c = cards[(size_t) marker]; const float x = (float) c->getRight() + 13;
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (x - 2, 10, 4, (float) cardH - 20, 2);
    }
private:
    DonatelloRackProcessor& proc; RackRoot& ed; std::vector<std::unique_ptr<ui::ModuleCard>> cards; std::vector<std::unique_ptr<AddButton>> gaps; std::unique_ptr<AddButton> add; int cardH = 500, marker = -1, panView = 0, panX = 0;
};

// ------------------------------------------------------------ menú visual de módulos
class ModulePicker : public juce::Component
{
public:
    ModulePicker (DonatelloRackProcessor& p, int pos, std::function<void()> close) : proc (p), insertAt (pos), onClose (std::move (close)) { setWantsKeyboardFocus (true); }
    juce::Rectangle<float> panel() const { return getLocalBounds().toFloat().withSizeKeepingCentre (std::min ((float) getWidth() - 40, 860.f), 420.f); }
    std::vector<Type> list() const { std::vector<Type> v; for (auto& T : catalog()) if (T.type != Type::Input) v.push_back (T.type); return v; }
    juce::Rectangle<float> tile (int i) const { const auto p = panel().reduced (24).withTrimmedTop (58); const float w = (p.getWidth() - 3 * 14) / 4, h = (p.getHeight() - 2 * 14) / 3; return { p.getX() + (float) (i % 4) * (w + 14), p.getY() + (float) (i / 4) * (h + 14), w, h }; }
    bool can (Type t) const { return info (t).available && proc.freeInstance (t) >= 0; }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.62f));
        const auto p = panel(); g.setColour (juce::Colour (0xff15171b)); g.fillRoundedRectangle (p, 18); g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (p, 18, 1);
        g.setColour (ui::text()); g.setFont (ui::font (22, true)); g.drawText (juce::String::fromUTF8 ("Añadir módulo"), p.reduced (26, 22).withHeight (30), juce::Justification::centredLeft);
        g.setColour (ui::dim()); g.setFont (ui::font (13)); g.drawText ("Esc para cerrar", p.reduced (26, 22).withHeight (30), juce::Justification::centredRight);
        auto L = list();
        for (int i = 0; i < (int) L.size(); ++i)
        {
            const auto& T = info (L[(size_t) i]); const auto r = tile (i); const bool ok = can (T.type); const auto c = juce::Colour (T.colour);
            ui::drawCard (g, r, c, ok, i == hover && ok);
            g.setColour (ok ? ui::text() : ui::dim()); g.setFont (ui::font (16, true)); g.drawFittedText (T.name, r.reduced (10).withHeight (r.getHeight() * 0.55f).toNearestInt(), juce::Justification::centredBottom, 2);
            g.setColour (ok ? c : ui::dim().withAlpha (0.6f)); g.setFont (ui::font (11, true));
            const juce::String sub = ! T.available ? juce::String::fromUTF8 ("PRÓXIMAMENTE") : ! ok ? (T.unique ? juce::String::fromUTF8 ("YA ESTÁ EN EL RACK") : juce::String::fromUTF8 ("MÁXIMO 4 COPIAS")) : juce::String (T.sub);
            g.drawText (sub, r.reduced (8).withTrimmedTop (r.getHeight() * 0.58f).withHeight (18).toNearestInt(), juce::Justification::centred);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { int h = -1; auto L = list(); for (int i = 0; i < (int) L.size(); ++i) if (tile (i).contains (e.position)) h = i; if (h != hover) { hover = h; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! panel().contains (e.position)) { onClose(); return; }
        auto L = list(); for (int i = 0; i < (int) L.size(); ++i) if (tile (i).contains (e.position) && can (L[(size_t) i])) { proc.addModule (L[(size_t) i], insertAt); onClose(); return; }
    }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { onClose(); return true; } return false; }
private:
    DonatelloRackProcessor& proc; int insertAt; std::function<void()> onClose; int hover = -1;
};

// ------------------------------------------------------------ editor
RackRoot::RackRoot (DonatelloRackProcessor& p) : proc (p)
{
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    statue = juce::ImageCache::getFromMemory (BinaryData::header_jpg, BinaryData::header_jpgSize).createCopy(); statue.desaturate();
    setLookAndFeel (&look);
    content = std::make_unique<RackContent> (proc, *this);
    view.setViewedComponent (content.get(), false); view.setScrollBarsShown (false, true, false, true); view.setScrollBarThickness (8); addAndMakeVisible (view);
    view.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId, juce::Colours::white.withAlpha (0.25f));
    for (auto* b : { &prev, &next, &ab, &more }) { addAndMakeVisible (b); b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17191e)); }
    addAndMakeVisible (presets); presets.setTextWhenNothingSelected ("Default");
    presets.onChange = [this] { const auto n = presets.getText(); if (n.isNotEmpty() && n != proc.currentPreset) { proc.loadPreset (n); toast ("Preset: " + n); } };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    ab.onClick = [this] { proc.toggleAB(); ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B"); toast (proc.abIsB ? "Comparando: B" : "Comparando: A"); };
    ab.setButtonText (proc.abIsB ? "A / [B]" : "[A] / B");
    more.onClick = [this] { presetMenu(); };
    proc.apvts.state.addListener (this);
    refreshPresets(); rebuild(); startTimerHz (30);
}
RackRoot::~RackRoot() { proc.apvts.state.removeListener (this); setLookAndFeel (nullptr); }

void RackRoot::rebuild() { const int x = view.getViewPositionX(); content->rebuild (view.getHeight() - 14); view.setViewPosition (x, 0); repaint(); }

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
    juce::PopupMenu m; m.addItem (1, "Guardar preset"); m.addItem (2, juce::String::fromUTF8 ("Guardar como…")); m.addItem (3, "Eliminar este preset", proc.currentPreset != "Default");
    m.addSeparator(); m.addItem (4, "Restablecer rack (solo INPUT)"); m.addItem (5, "Abrir carpeta de presets");
    juce::PopupMenu sz; for (int k : { 60, 72, 85, 100, 125, 150 }) sz.addItem (100 + k, juce::String (k) + " %"); m.addSeparator(); m.addSubMenu (juce::String::fromUTF8 ("Tamaño de la ventana"), sz);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [this] (int r)
    {
        auto askName = [this] (const juce::String& def)
        {
            auto* w = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon, this);
            w->addTextEditor ("n", def); w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int res) { if (res == 1 && proc.savePreset (w->getTextEditorContents ("n"))) { refreshPresets(); toast ("Preset guardado"); } }), true);
        };
        if (r == 1) { if (proc.currentPreset == "Default") askName ("Mi cadena"); else if (proc.savePreset (proc.currentPreset)) toast ("Preset guardado"); }
        else if (r == 2) askName (proc.currentPreset == "Default" ? "Mi cadena" : proc.currentPreset + " 2");
        else if (r == 3) { proc.presetFolder().getChildFile (proc.currentPreset + ".donnierack").deleteFile(); proc.loadDefault(); refreshPresets(); toast ("Preset eliminado"); }
        else if (r == 4) { proc.loadDefault(); refreshPresets(); }
        else if (r == 5) proc.presetFolder().startAsProcess();
        else if (r > 100 && onScale) onScale ((float) (r - 100) / 100.f);
    });
}

void RackRoot::timerCallback()
{
    content->tick();
    if (toastUntil && juce::Time::getMillisecondCounter() > toastUntil) { toastUntil = 0; repaint(); }
    static int k = 0; if (++k % 6 == 0) repaint (flowArea());
}

void RackRoot::resized()
{
    auto top = getLocalBounds().removeFromTop (84).reduced (24, 20);
    more.setBounds (top.removeFromRight (44)); top.removeFromRight (16); ab.setBounds (top.removeFromRight (84)); top.removeFromRight (16);
    next.setBounds (top.removeFromRight (40)); prev.setBounds (top.removeFromRight (40)); top.removeFromRight (12); presets.setBounds (top.removeFromRight (juce::jlimit (150, 280, getWidth() - 780)));
    view.setBounds (4, 92, getWidth() - 8, getHeight() - 92 - 86);
    if (picker) picker->setBounds (getLocalBounds());
    rebuild();
}

void RackRoot::paint (juce::Graphics& g)
{
    juce::ColourGradient bgG (juce::Colour (0xff1b1d21), 0, 0, juce::Colour (0xff0e0f11), 0, (float) getHeight(), false); g.setGradientFill (bgG); g.fillAll();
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
    // flujo de señal
    const auto fa = flowArea().toFloat(); g.setColour (juce::Colour (0xff1a1c20)); g.fillRoundedRectangle (fa, 14); g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (fa, 14, 1);
    ui::spacedText (g, "SIGNAL FLOW", { fa.getX() + 22, fa.getY(), 0, fa.getHeight() }, 15, 1.6f, ui::text().withAlpha (0.8f));
    float x = fa.getX() + 168; auto ch = proc.getChain(); std::vector<Slot> all { { Type::Input, 0 } }; all.insert (all.end(), ch.begin(), ch.end());
    for (size_t i = 0; i < all.size(); ++i)
    {
        const auto& T = info (all[i].type); const auto c = juce::Colour (T.colour); bool on = true;
        if (all[i].type != Type::Input) if (auto* pp = proc.param (all[i].type, all[i].inst, "on")) on = pp->getValue() > 0.5f;
        juce::String nm (T.name); const float w = ui::font (14).getStringWidthFloat (nm) + 44; if (x + w > fa.getRight() - 10) { g.setColour (ui::dim()); g.drawText (juce::String::fromUTF8 ("…"), (int) x, (int) fa.getY(), 30, (int) fa.getHeight(), juce::Justification::centred); break; }
        const auto r = juce::Rectangle<float> (x, fa.getCentreY() - 17, w, 34);
        const bool sel = (int) i - 1 == selected;
        { juce::ColourGradient cg (juce::Colour (0xff2c2f36), 0, r.getY(), juce::Colour (0xff1e2024), 0, r.getBottom(), false); g.setGradientFill (cg); g.fillRoundedRectangle (r, 9); }
        if (sel) { juce::Path pp; pp.addRoundedRectangle (r, 9); ui::glowStroke (g, pp, c, 1.6f, 8); g.setColour (c.withAlpha (0.12f)); g.fillRoundedRectangle (r, 9); }
        else { g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r, 9, 1); }
        g.setColour (on ? ui::text() : ui::dim()); g.setFont (ui::font (14)); g.drawText (nm, r, juce::Justification::centred);
        x += w; if (i + 1 < all.size()) { g.setColour (ui::dim()); g.setFont (ui::font (18)); g.drawText (juce::String::fromUTF8 ("→"), (int) x, (int) fa.getY(), 34, (int) fa.getHeight(), juce::Justification::centred); x += 34; }
    }
    if (toastUntil)
    {
        const auto tr = juce::Rectangle<float> ((float) getWidth() / 2 - 170, 96, 340, 34); g.setColour (juce::Colour (0xff22252b)); g.fillRoundedRectangle (tr, 10);
        g.setColour (ui::text()); g.setFont (ui::font (14, true)); g.drawText (toastText, tr, juce::Justification::centred);
    }
}
