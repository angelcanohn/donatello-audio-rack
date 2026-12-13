#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "dsp/ACDelayEngine.h"
#include <atomic>

class ACDelayProcessor : public juce::AudioProcessor
{
public:
    ACDelayProcessor();
    ~ACDelayProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AC Delay"; }
    bool acceptsMidi()  const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // --- para la interfaz ---------------------------------------------------
    std::atomic<float> hostBpm { 120.0f };     // BPM que manda el DAW
    std::atomic<float> peakL { 0.f }, peakR { 0.f };
    std::atomic<float> shownBpm { 120.0f };    // el que se usa de verdad (host o tap)
    // tiempo en segundos que suena cada lado de cada unidad, ya resuelto (para la línea de tiempo)
    std::atomic<float> liveTime[ac::kUnits][2];

    void tapTempo();                            // la interfaz la llama en cada toque

    juce::RangedAudioParameter* p (const juce::String& id) const { return apvts.getParameter (id); }
    float v (const juce::String& id) const { auto* q = apvts.getRawParameterValue (id); return q ? q->load() : 0.f; }
    int   vi (const juce::String& id) const { return (int) std::lround (v (id)); }
    bool  vb (const juce::String& id) const { return v (id) > 0.5f; }

private:
    void pullParams();
    double currentBpm() const;

    ac::ACDelayEngine engine;
    double fs = 48000.0;
    std::vector<double> taps;                   // marcas de tiempo del TAP, en ms
    double lastTap = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ACDelayProcessor)
};
