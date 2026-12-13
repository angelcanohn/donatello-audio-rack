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
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void loadCustomBgFromDisk();
    void chooseCustomBg();
    void clearCustomBg();
    void saveBgOpacity();
    juce::File configDir() const { return proc.presetFolder().getParentDirectory(); }
    juce::File customBgFile() const { return configDir().getChildFile ("custom_bg.img"); }
    bool inWheel = false;   // protección contra reentrada de la rueda
    int lastVX = -1;
    int animTarget = -1, downView = 0, dragMode = 0; bool dragged = false;
    std::unique_ptr<juce::FileChooser> bgChooser;

    DonatelloRackProcessor& proc; ui::Look look;
    juce::Viewport view; std::unique_ptr<RackContent> content; std::unique_ptr<ModulePicker> picker; std::unique_ptr<juce::Component> eqWin;
    juce::ComboBox presets; juce::TextButton prev { "<" }, next { ">" }, ab { "A / B" }, more { "..." };
    juce::String toastText; juce::uint32 toastUntil = 0;
public:
    int selected = -2; juce::Image logo;
    // skins: 0 clásico · 1 kawaii · 2 rock · 3 épico (preferencia global, se guarda en disco)
    int skin = 0;
    juce::Image skinBg[4], skinBgFade[4], skinLeft[4], skinRight[4], kawaiiMid, kawaiiBadge, customBg, customBgFade;
    float bgOpacity = 0.88f;
    void setSkin (int s, bool save);
    juce::Colour accent() const { return skin == 1 ? juce::Colour (0xffff74cb) : skin == 2 ? juce::Colour (0xffff2e7a) : skin == 3 ? juce::Colour (0xffe2aa58) : juce::Colour (0xff8b5cf6); }
    juce::Rectangle<float> logoArea() const { return { 14, 10, juce::jmin (440.f, (float) getWidth() * 0.32f), 64 }; }
    void logoMenu();
    void paintHeader (juce::Graphics&);
    void paintOverChildren (juce::Graphics&) override;
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackRoot)
};

// Ventana del plugin: reescalado automático suave (alto base 726) con esquinas fijas y fondo sin recortes verticales
class DonatelloRackEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int kBaseH = 726;
    explicit DonatelloRackEditor (DonatelloRackProcessor& p) : AudioProcessorEditor (p), proc (p), root (p)
    {
        addAndMakeVisible (root);
        root.onWantWidth = [this] (int w)
        {
            if (w > 0)
            {
                if (savedW == 0) savedW = getWidth();
                if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
                setResizeLimits (640, 360, 4000, 1800);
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
        root.onScale = [this] (float s)
        {
            s = juce::jlimit (0.5f, 1.8f, s);
            proc.apvts.state.setProperty ("uiScale", s, nullptr);
            if (root.fitOn && ideal > 0) fit (true);
            else applySize (juce::roundToInt ((float) getWidth() / scale * s), juce::roundToInt ((float) kBaseH * s));
        };
        root.fitOn = (bool) proc.apvts.state.getProperty ("uiFit", true);
        root.onFitToggle = [this] { root.fitOn = ! root.fitOn; proc.apvts.state.setProperty ("uiFit", root.fitOn, nullptr); updateAspectLock(); if (root.fitOn) fit (true); };
        root.onIdealWidth = [this] (int w)
        {
            const bool changed = (w != ideal);
            ideal = w;
            if (savedW > 0 || ! root.fitOn) { updateAspectLock(); return; }
            const int curDesignW = juce::roundToInt ((float) getWidth() / juce::jmax (0.4f, scale));
            if (! changed && std::abs (curDesignW - ideal) <= 4) { updateAspectLock(); return; }
            if (auto* c = getConstrainer()) c->setFixedAspectRatio (0.0);
            juce::Component::SafePointer<DonatelloRackEditor> sp (this);
            juce::MessageManager::callAsync ([sp] { if (sp != nullptr && sp->root.fitOn) sp->fit (false); });
        };
        setResizable (true, true); setResizeLimits (580, 360, 4000, 1800);
        const float s = juce::jlimit (0.5f, 1.8f, (float) (double) proc.apvts.state.getProperty ("uiScale", 0.72)); scale = s;
        setSize (juce::roundToInt (1180.f * s), juce::roundToInt ((float) kBaseH * s));
    }
    void updateAspectLock()
    {
        auto* c = getConstrainer();
        if (c == nullptr || savedW > 0 || ideal <= 0) return;
        juce::Rectangle<int> scr;
        if (auto* d = isShowing() ? juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()) : juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) scr = d->userArea;
        const int maxW = scr.isEmpty() ? 3000 : scr.getWidth() - 80;
        const int maxH = scr.isEmpty() ? 1500 : scr.getHeight() - 100;
        const int minH = juce::roundToInt ((float) kBaseH * 0.5f);
        if (root.fitOn && (float) ideal * 0.5f <= (float) maxW)
        {
            const int minW = juce::roundToInt ((float) ideal * 0.5f);
            c->setFixedAspectRatio ((double) ideal / (double) kBaseH);
            setResizeLimits (juce::jmax (580, minW), minH, juce::jmin (4000, maxW), juce::jmin (1800, maxH));
        }
        else
        {
            c->setFixedAspectRatio (0.0);
            setResizeLimits (580, minH, juce::jmin (4000, maxW), juce::jmin (1800, maxH));
        }
    }
    void fit (bool force)
    {
        if (savedW > 0 || ideal <= 0) return;
        juce::Rectangle<int> scr;
        if (auto* d = isShowing() ? juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()) : juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) scr = d->userArea;
        const int maxW = scr.isEmpty() ? 3000 : scr.getWidth() - 80, maxH = scr.isEmpty() ? 1500 : scr.getHeight() - 100;
        const float pref = (float) (double) proc.apvts.state.getProperty ("uiScale", 0.72);
        float s = std::min ({ pref, (float) maxW / (float) ideal, (float) maxH / (float) kBaseH });
        s = juce::jlimit (0.5f, 1.8f, s);
        const int w = std::min (maxW, juce::roundToInt ((float) ideal * s)), h = juce::roundToInt ((float) kBaseH * s);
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
        if (! applying && savedW == 0 && isShowing() && juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.apvts.state.setProperty ("uiScale", scale, nullptr);
        root.setTransform (juce::AffineTransform::scale (scale));
        root.setBounds (0, 0, juce::roundToInt ((float) getWidth() / scale), kBaseH);
    }
private:
    DonatelloRackProcessor& proc; RackRoot root; float scale = 1; int savedW = 0, ideal = 0; bool applying = false;
};
