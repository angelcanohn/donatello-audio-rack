#pragma once
#include "PluginProcessor.h"

// Fase 1: interfaz provisional (controles genéricos). La interfaz del rack llega en la fase 2.
class DonatelloRackEditor : public juce::AudioProcessorEditor
{
public:
    explicit DonatelloRackEditor (DonatelloRackProcessor& p) : AudioProcessorEditor (p), generic (p)
    {
        addAndMakeVisible (generic); setResizable (true, true); setSize (720, 640);
    }
    void resized() override { generic.setBounds (getLocalBounds()); }
private:
    juce::GenericAudioProcessorEditor generic;
};
