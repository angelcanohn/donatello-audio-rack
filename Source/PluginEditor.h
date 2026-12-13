#pragma once
#include "PluginProcessor.h"
#include "ui/Cards.h"
#include "BinaryData.h"

class RackContent;
class ModulePicker;

class RackRoot : public juce::Component, public ui::OverlayHost, public juce::DragAndDropContainer, private juce::Timer, private juce::ValueTree::Listener
{
public:
    explicit RackRoot (DonatelloRackProcessor&);
    ~RackRoot() override;
    std::function<void (float)> onScale;   // tamaño de la ventana (0,6 – 1,5)
    std::function<void (int)> onWantWidth;   // pide a la ventana un ancho mínimo (en unidades de diseño); 0 = volver al ancho anterior
    std::function<void (int)> onIdealWidth;  // ancho (en unidades de diseño) para ver TODOS los módulos sin desplazar
    std::function<void()> onFitToggle; bool fitOn = true;   // «Ajustar tamaño automáticamente»
    void paint (juce::Graphics&) override;
    void resized() override;
    void handleCommandMessage (int) override { rebuild(); refreshPresets(); }
    void rebuild();
    void openPicker (int insertPos);
    void openSweetEQ (int inst) override;
    void openAdvanced (rack::Type t, int inst) override;
    void toast (const juce::String& s) { toastText = s; toastUntil = juce::Time::getMillisecondCounter() + 2200; repaint(); }

private:
    void timerCallback() override;
    void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree&) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree&, int) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void valueTreeChildOrderChanged (juce::ValueTree& p, int, int) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void triggerRebuild() { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<RackRoot> (this)] { if (sp) sp->rebuild(); }); }
    void refreshPresets();
    void presetMenu();
    void stepPreset (int d);
    // Franja inferior ultra-fina (~26 px) debajo del piso negro reflectante
    juce::Rectangle<int> flowArea() const { return { 12, getHeight() - 32, getWidth() - 24, 26 }; }
    juce::Rectangle<float> navMap() const { const auto f = flowArea().toFloat(); return { f.getX() + 34.f, f.getY() + 1.f, f.getWidth() - 34.f - 62.f, f.getHeight() - 2.f }; }
    float navPinW() const { return juce::jmin (116.f, navMap().getWidth() * 0.14f); }
    juce::Rectangle<float> navMid() const { const auto m = navMap(); return m.reduced (navPinW() + 4.f, 0.f); }
    std::array<juce::Rectangle<float>, 3> navButtons() const;   // inicio · final · añadir
    float navScale() const;
    juce::Rectangle<float> navFrame() const;
    void goTo (int pos);
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool inWheel = false;   // protección contra reentrada de la rueda
    int lastVX = -1;
    int animTarget = -1, downView = 0, dragMode = 0; bool dragged = false;

    DonatelloRackProcessor& proc; ui::Look look;
    juce::Viewport view; std::unique_ptr<RackContent> content; std::unique_ptr<ModulePicker> picker; std::unique_ptr<juce::Component> eqWin;
    juce::ComboBox presets; juce::TextButton prev { "<" }, next { ">" }, ab { "A / B" }, more { "..." };
    juce::String toastText; juce::uint32 toastUntil = 0;
public:
    int selected = -2; juce::Image logo, statue;
    // skins: 0 clásico · 1 kawaii · 2 rock · 3 épico (preferencia global, se guarda en disco)
    int skin = 0; juce::Image skHdr[4], skHdr2[4], skFlow[4], skDeco[4];
    void setSkin (int s, bool save);
    juce::Colour accent() const { return skin == 1 ? juce::Colour (0xfff29ad0) : skin == 2 ? juce::Colour (0xffc65cf2) : skin == 3 ? juce::Colour (0xffd2a05a) : juce::Colour (0xff8b5cf6); }
    juce::Rectangle<float> logoArea() const { return { 14, 10, juce::jmin (440.f, (float) getWidth() * 0.3f), 70 }; }
    void logoMenu();
    void paintHeader (juce::Graphics&);
    void paintOverChildren (juce::Graphics&) override;
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackRoot)
};

// Ventana del plugin: todo el rack se dibuja a tamaño de diseño (alto 700) y se escala al tamaño de la ventana
class DonatelloRackEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int kBaseH = 626;
    explicit DonatelloRackEditor (DonatelloRackProcessor& p) : AudioProcessorEditor (p), proc (p), root (p)
    {
        addAndMakeVisible (root);
        root.onWantWidth = [this] (int w)
        {
            if (w > 0)
            {
                if (savedW == 0) savedW = getWidth();
                if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
                setResizeLimits (640, 320, 4000, 1600);
                const int want = juce::roundToInt ((float) w * scale);
                if (getWidth() < want) applySize (want, getHeight());
            }
            else if (savedW > 0)
            {
                if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
                applySize (savedW, getHeight());
                savedW = 0;
                updateAspectLock();
                if (root.fitOn) fit (true);
            }
        };
        root.onScale = [this] (float s) { proc.apvts.state.setProperty ("uiScale", s, nullptr); if (root.fitOn && ideal > 0) fit (true); else applySize (juce::roundToInt (getWidth() / scale * s), juce::roundToInt (kBaseH * s)); };
        root.fitOn = (bool) proc.apvts.state.getProperty ("uiFit", true);
        root.onFitToggle = [this] { root.fitOn = ! root.fitOn; proc.apvts.state.setProperty ("uiFit", root.fitOn, nullptr); updateAspectLock(); if (root.fitOn) fit (true); };
        root.onIdealWidth = [this] (int w)
        {
            const bool changed = (w != ideal);
            ideal = w;
            if (savedW > 0 || ! root.fitOn) { updateAspectLock(); return; }
            const int curDesignW = juce::roundToInt ((float) getWidth() / juce::jmax (0.4f, scale));
            if (! changed && std::abs (curDesignW - ideal) <= 4) { updateAspectLock(); return; }
            // Desbloquea la proporción antes de ajustar el tamaño para evitar el salto grande→pequeño al quitar un módulo
            if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
            juce::Component::SafePointer<DonatelloRackEditor> sp (this);
            juce::MessageManager::callAsync ([sp] { if (sp != nullptr && sp->root.fitOn) sp->fit (false); });
        };
        setResizable (true, true); setResizeLimits (540, 317, 4000, 1600);
        const float s = (float) (double) proc.apvts.state.getProperty ("uiScale", 0.72); scale = s;
        setSize (juce::roundToInt (1080 * s), juce::roundToInt (kBaseH * s));
    }
    void updateAspectLock()
    {
        auto* c = getConstrainer();
        if (c == nullptr || savedW > 0 || ideal <= 0) return;
        juce::Rectangle<int> scr;
        if (auto* d = isShowing() ? juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()) : juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) scr = d->userArea;
        const int maxW = scr.isEmpty() ? 3000 : scr.getWidth() - 80;
        const int maxH = scr.isEmpty() ? 1400 : scr.getHeight() - 100;
        const int minH = juce::roundToInt ((float) kBaseH * 0.5f);
        // Si la cadena entera cabe al menos al 50% en el monitor, bloquea zoom proporcional; si supera el monitor, permite scroll sin sacar OUTPUT de la pantalla
        if (root.fitOn && (float) ideal * 0.5f <= (float) maxW)
        {
            const int minW = juce::roundToInt ((float) ideal * 0.5f);
            c->setFixedAspectRatio ((double) ideal / (double) kBaseH);
            setResizeLimits (juce::jmax (540, minW), minH, juce::jmin (4000, maxW), juce::jmin (1600, maxH));
        }
        else
        {
            c->setFixedAspectRatio (0.0);
            setResizeLimits (juce::jmax (540, juce::roundToInt (1080.f * 0.5f)), minH, juce::jmin (4000, maxW), juce::jmin (1600, maxH));
        }
    }
    // Ajuste automático: la ventana se ensancha para mostrar todos los módulos al tamaño elegido; si no cabe en la pantalla,
    // toda la interfaz se achica (hasta 50 %) para que quepa. Nunca más grande que la pantalla.
    void fit (bool force)
    {
        if (savedW > 0 || ideal <= 0) return;   // con el EQ / ventana avanzada abiertos no se toca
        juce::Rectangle<int> scr;
        if (auto* d = isShowing() ? juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()) : juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) scr = d->userArea;
        const int maxW = scr.isEmpty() ? 3000 : scr.getWidth() - 80, maxH = scr.isEmpty() ? 1400 : scr.getHeight() - 100;
        const float pref = (float) (double) proc.apvts.state.getProperty ("uiScale", 0.72);
        float s = std::min ({ pref, (float) maxW / (float) ideal, (float) maxH / (float) kBaseH });
        s = juce::jlimit (0.5f, 2.5f, s);
        const int w = std::min (maxW, juce::roundToInt ((float) ideal * s)), h = juce::roundToInt (kBaseH * s);
        if (force || std::abs (w - getWidth()) > 2 || std::abs (h - getHeight()) > 2) applySize (w, h);
        else updateAspectLock();
    }
    void applySize (int w, int h)
    {
        applying = true;
        if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
        setSize (w, h);
        applying = false;
        updateAspectLock();
    }
    void handleCommandMessage (int c) override { root.handleCommandMessage (c); }
    void resized() override
    {
        scale = juce::jlimit (0.4f, 2.5f, (float) getHeight() / (float) kBaseH);
        if (! applying && savedW == 0 && isShowing() && juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.apvts.state.setProperty ("uiScale", scale, nullptr);   // la esquina arrastrada a mano = nuevo tamaño preferido
        root.setTransform (juce::AffineTransform::scale (scale)); root.setBounds (0, 0, juce::roundToInt ((float) getWidth() / scale), kBaseH);
    }
private:
    DonatelloRackProcessor& proc; RackRoot root; float scale = 1; int savedW = 0, ideal = 0; bool applying = false;
};
