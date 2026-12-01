#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/SweetTrick.h"
#include "dsp/DualComp.h"
#include "dsp/Silk.h"
#include "dsp/Echology.h"
#include "dsp/TripleSpace.h"

// Donatello Audio Rack: Input → Sweet Trick → Dual Comp → Silk → Triple Space → Echology → Output
class DonatelloRackProcessor : public juce::AudioProcessor, private juce::Thread
{
public:
    DonatelloRackProcessor();
    ~DonatelloRackProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Donatello Audio Rack"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 9.0; }   // colas de reverb y delay
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& echoTimeChoices (int engine);

    // medidores (UI)
    std::atomic<float> mFetGR { 0 }, mOptoGR { 0 }, mSilkGR { 0 }, mOutL { 0 }, mOutR { 0 };
    std::atomic<double> hostBpm { 120 };

private:
    void run() override;               // genera las IR de Triple Space fuera del hilo de audio
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    std::atomic<float>* ecA[3] {}; std::atomic<float>* ecT[3] {};   // punteros cacheados: sin búsquedas ni memoria en el hilo de audio
    double echoSeconds (int engine, double bpm) const;

    dn::SweetTrick sweet; dn::DualComp dual; dn::Silk silk; dn::Echology echo;
    dn::TripleSpaceWetEQ tsWet; juce::dsp::Convolution tsConv { juce::dsp::Convolution::NonUniform { 512 } };
    juce::AudioBuffer<float> tsBuf; juce::SmoothedValue<float> tsGain, inGain, outGain;
    std::atomic<float> tsDecayWanted { 1 }, tsDecayLoaded { -1 }; double sr = 48000;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonatelloRackProcessor)
};
