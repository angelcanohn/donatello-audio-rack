#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ui/Vintage.h"
#include <memory>
#include <vector>

/* perilla con su rotulo y su rango, como las del panel */
class KnobBox : public juce::Component
{
public:
    KnobBox (const juce::String& caption, const juce::String& lo, const juce::String& hi,
             juce::Colour accent, bool darkText = false, float capH = 13.f);
    juce::Slider slider;
    void setCaption (const juce::String& s) { cap = s; repaint(); }
    void setRange (const juce::String& lo, const juce::String& hi) { loT = lo; hiT = hi; repaint(); }
    void setValueText (const juce::String& s) { valT = s; repaint(); }
    void setPlaqueStyle (bool p) { plaqueStyle = p; repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::String cap, loT, hiT, valT;
    juce::Colour acc; bool dark, plaqueStyle = true; float capHeight;
};

/* boton de encendido redondo */
class PowerButton : public juce::Button
{
public:
    PowerButton() : juce::Button ("pwr") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

/* TAP, con la nota de que redondea al BPM */
class TapButton : public vu::VButton
{
public:
    TapButton() : vu::VButton ("TAP") { setFontHeight (25.f); setItalicText (true); }
    void paintButton (juce::Graphics&, bool, bool) override;
};

/* una de las tres pestañas */
class UnitTab : public juce::Button
{
public:
    UnitTab (int idx, ACDelayProcessor& p);
    void paintButton (juce::Graphics&, bool, bool) override;
    void setMixText (const juce::String& s) { mix = s; repaint(); }
private:
    int i; ACDelayProcessor& proc; juce::String mix { "0%" };
};

/* la pantalla LED: L · BPM · R, con los lados arrastrables */
class LedDisplay : public juce::Component
{
public:
    explicit LedDisplay (ACDelayProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider sideL, sideR;         /* transparentes, encima de cada columna */
    std::function<juce::String (int)> sideText;   /* 0 = izquierda, 1 = derecha */
    std::function<juce::String (int)> sideNum;
    bool dualActive = false;
private:
    ACDelayProcessor& proc;
};

/* la linea de tiempo de los ecos */
class Timeline : public juce::Component, private juce::Timer
{
public:
    explicit Timeline (ACDelayProcessor& p);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    ACDelayProcessor& proc;
    float shown[ac::kUnits][2] {};
};

/* medidor de salida */
class OutMeter : public juce::Component, private juce::Timer
{
public:
    explicit OutMeter (ACDelayProcessor& p);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    ACDelayProcessor& proc; float pk[2] { 0.f, 0.f };
};

/* ------------------------------------------------------------------ editor */
class ACDelayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ACDelayEditor (ACDelayProcessor&);
    ~ACDelayEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void bindUnit (int u);                 /* reconecta todos los controles a la unidad abierta */
    void refreshUnitUI();                  /* estados que dependen del modo y de la base de tiempo */
    void timerCallback() override;
    void buildPresetMenu();
    void savePresetDialog();
    void loadPreset (const juce::File&);
    void deleteCurrentPreset();
    void randomise();
    juce::File presetDir() const;

    ACDelayProcessor& proc;
    vu::VintageLook look;
    int openTab = 0, lastBase = -1;

    /* cabecera */
    vu::VButton bPrev { "<" }, bNext { ">" }, bSave, bTrash, bDice;
    PowerButton bPower;
    juce::ComboBox presetBox;
    juce::File currentPreset;

    /* pestañas */
    std::unique_ptr<UnitTab> tab[ac::kUnits];

    /* linea de tiempo */
    std::unique_ptr<Timeline> timeline;

    /* panel principal */
    TapButton bTap; vu::VButton bLofi { "LoFi" };
    std::unique_ptr<KnobBox> kAnalog, kDelay, kFeedback, kDry, kWet, kOut;
    vu::VButton bInvL, bInvR, bPing, bDual, bMono;
    vu::VButton bBaseBpm { "BPM" }, bBaseHost { "HOST" }, bBaseMs { "MS" };
    std::unique_ptr<LedDisplay> disp;
    std::unique_ptr<OutMeter> meter;

    /* sub-paneles */
    std::unique_ptr<KnobBox> kModDepth, kModRate;
    std::unique_ptr<KnobBox> kPanRate, kPanDepth;
    std::unique_ptr<KnobBox> kHpf, kLpf;
    std::unique_ptr<KnobBox> kSend, kDuck;
    vu::VButton bPanSync { "SYNC" }, bPanOn, bLink;
    class WaveButton : public vu::VButton { public: int kind = 0; void paintButton (juce::Graphics&, bool, bool) override; };
    WaveButton bWaveSin, bWaveTri, bWaveSqr;
    juce::ComboBox panDiv;
    vu::VButton bRoom { "ROOM" }, bPlate { "PLATE" }, bHall { "HALL" };
    std::unique_ptr<KnobBox> kSize;

    /* conexiones que se rehacen al cambiar de pestaña */
    std::vector<std::unique_ptr<SA>> uSliders;
    std::vector<std::unique_ptr<BA>> uButtons;
    std::vector<std::unique_ptr<CA>> uCombos;
    /* conexiones fijas (maestras) */
    std::vector<std::unique_ptr<SA>> mSliders;
    std::vector<std::unique_ptr<BA>> mButtons;

    juce::Rectangle<int> rHeader, rTabs, rTl, rCream, rSubs;
    juce::Rectangle<int> sp[5];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ACDelayEditor)
};
