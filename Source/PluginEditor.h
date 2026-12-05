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
    juce::Rectangle<int> flowArea() const { return { 16, getHeight() - 74, getWidth() - 32, 58 }; }
    // navegador global (abajo): mapa de todo el rack con la ventana visible, como el «universo» de un DAW
    juce::Rectangle<float> navMap() const { const auto f = flowArea().toFloat(); return { f.getX() + 56, f.getY() + 8, f.getWidth() - 56 - 100, f.getHeight() - 16 }; }
    float navPinW() const { return juce::jmin (110.f, navMap().getWidth() * 0.14f); }
    juce::Rectangle<float> navMid() const { const auto m = navMap(); return m.reduced (navPinW() + 6, 0); }   // INPUT y OUTPUT fijos en los extremos del mapa
    std::array<juce::Rectangle<float>, 3> navButtons() const;   // inicio · final · añadir
    float navScale() const;
    juce::Rectangle<float> navFrame() const;
    void goTo (int pos);
    void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    float navGrab = 0; int lastVX = -1;
    int animTarget = -1, hoverNav = -1, downView = 0, dragMode = 0; bool dragged = false;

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
    static constexpr int kBaseH = 708;
    explicit DonatelloRackEditor (DonatelloRackProcessor& p) : AudioProcessorEditor (p), proc (p), root (p)
    {
        addAndMakeVisible (root);
        root.onWantWidth = [this] (int w)
        {
            if (w > 0) { if (savedW == 0) savedW = getWidth(); const int want = juce::roundToInt ((float) w * scale); if (getWidth() < want) setSize (want, getHeight()); }
            else if (savedW > 0) { setSize (savedW, getHeight()); savedW = 0; }
        };
        root.onScale = [this] (float s) { proc.apvts.state.setProperty ("uiScale", s, nullptr); setSize (juce::roundToInt (getWidth() / scale * s), juce::roundToInt (kBaseH * s)); };
        setResizable (true, true); setResizeLimits (480, 300, 4000, 1600);
        const float s = (float) (double) proc.apvts.state.getProperty ("uiScale", 0.72); scale = s;
        setSize (juce::roundToInt (1500 * s), juce::roundToInt (kBaseH * s));
    }
    void handleCommandMessage (int c) override { root.handleCommandMessage (c); }
    void resized() override
    {
        scale = juce::jlimit (0.4f, 2.5f, (float) getHeight() / (float) kBaseH);
        root.setTransform (juce::AffineTransform::scale (scale)); root.setBounds (0, 0, juce::roundToInt ((float) getWidth() / scale), kBaseH);
    }
private:
    DonatelloRackProcessor& proc; RackRoot root; float scale = 1; int savedW = 0;
};
