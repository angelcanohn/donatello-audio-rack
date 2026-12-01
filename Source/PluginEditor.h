#pragma once
#include "PluginProcessor.h"
#include "ui/Cards.h"

class RackContent;
class ModulePicker;

class DonatelloRackEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer, private juce::ValueTree::Listener
{
public:
    explicit DonatelloRackEditor (DonatelloRackProcessor&);
    ~DonatelloRackEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void handleCommandMessage (int) override { rebuild(); refreshPresets(); }
    void rebuild();
    void openPicker (int insertPos);
    void toast (const juce::String& s) { toastText = s; toastUntil = juce::Time::getMillisecondCounter() + 2200; repaint(); }

private:
    void timerCallback() override;
    void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree&) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree&, int) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void valueTreeChildOrderChanged (juce::ValueTree& p, int, int) override { if (p.hasType ("CHAIN")) triggerRebuild(); }
    void triggerRebuild() { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<DonatelloRackEditor> (this)] { if (sp) sp->rebuild(); }); }
    void refreshPresets();
    void presetMenu();
    void stepPreset (int d);
    juce::Rectangle<int> flowArea() const { return { 16, getHeight() - 74, getWidth() - 32, 58 }; }

    DonatelloRackProcessor& proc; ui::Look look;
    juce::Viewport view; std::unique_ptr<RackContent> content; std::unique_ptr<ModulePicker> picker;
    juce::ComboBox presets; juce::TextButton prev { "<" }, next { ">" }, ab { "A / B" }, more { "..." };
    juce::String toastText; juce::uint32 toastUntil = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonatelloRackEditor)
};
