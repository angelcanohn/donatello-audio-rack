#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "rack/ModuleTypes.h"
#include "dsp/SweetTrick.h"
#include "dsp/DualComp.h"
#include "dsp/Silk.h"
#include "dsp/Echology.h"
#include "dsp/TripleSpace.h"
#include "dsp/AnalogDoubler.h"
#include "dsp/InputOutput.h"
#include "dsp/Preamp1073.h"
#include "dsp/Exciter.h"
#include "dsp/SweetAir.h"
#include "dsp/Smooth.h"
#include "dsp/Glass.h"
#include "dsp/Smack.h"
#include "dsp/SpaceVerb.h"
#include "dsp/NoiseReduction.h"
#include "dsp/PitchFix.h"
#include "dsp/QuadBlend.h"
#include "dsp/Limiter.h"

// Donatello Audio Rack — cadena modular: INPUT + los módulos que el usuario añade, en el orden visual
class DonatelloRackProcessor : public juce::AudioProcessor, private juce::Thread, private juce::ValueTree::Listener
{
public:
    bool tsAlgo = false;   // motor nuevo de SPACE (algorítmico). Apagado hasta que se apruebe: el plugin suena igual que siempre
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
    double getTailLengthSeconds() const override { return 9.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- cadena (hilo de mensajes)
    juce::ValueTree chainTree();                                  // hijos "M" con propiedades type, inst
    std::vector<rack::Slot> getChain();
    bool addModule (rack::Type t, int position);                  // position: índice en la cadena (sin contar INPUT)
    bool duplicateModule (int position);
    void removeModule (int position);
    void moveModule (int from, int to);
    int freeInstance (rack::Type t);
    juce::RangedAudioParameter* param (rack::Type t, int inst, const char* p) { return apvts.getParameter (rack::pid (t, inst, p)); }
    void resetInstance (rack::Type t, int inst);

    // ---- presets y A/B
    juce::File presetFolder() const;
    juce::StringArray presetNames() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::String& name);
    void loadDefault();
    void ensureOutput(); bool isFixed (int position); int lastMovable();
    juce::String currentPreset { "Default" };
    void toggleAB();
    bool abIsB = false;

    // ---- medidores para la interfaz
    std::atomic<float> hxIn[rack::kInstances] {}; std::atomic<float> hxDrive[rack::kInstances] {}, nrRed[rack::kInstances] {}, grFet[rack::kInstances] {}, grOpto[rack::kInstances] {}, dcIn[rack::kInstances] {}, dcOut[rack::kInstances] {}, grSilk[rack::kInstances] {}, grSilkA[rack::kInstances] {}, outL { 0 }, outR { 0 }, inL { 0 }, inR { 0 };
    // medidor de INPUT: pico exacto desde la última lectura de la interfaz (se lee con exchange) y RMS (300 ms)
    std::atomic<float> inPkL { 0 }, inPkR { 0 }, inRmsL { 0 }, inRmsR { 0 }; float rmsAccL = 0, rmsAccR = 0;
    std::atomic<float> grQuad[rack::kInstances][4] {};   // reducción de ENERGY · WARMTH · BODY · PUNCH
    std::atomic<double> hostBpm { 120 };
    // espectro de entrada de cada SILK (FIFO de un productor / un consumidor)
    struct SpecFifo { juce::AbstractFifo fifo { 8192 }; std::vector<float> buf = std::vector<float> (8192); void push (const float* L, const float* R, int n); int pull (float* dst, int max); };
    SpecFifo silkFifo[rack::kInstances], sweetFifo[rack::kInstances], sweetPreFifo[rack::kInstances];
    std::atomic<int> sweetWatch { -1 };
    std::atomic<float> sweetDyn[rack::kInstances][6] {};   // dB que suma ahora la parte dinámica de cada banda   // instancia de Sweet Trick cuyo analizador está abierto
    dn::SweetSettings sweetSettings (int inst) const;
    double echoSeconds (int inst, int engine, double bpm) const;   // tiempo real de cada motor de ECHOLOGY (lista, sync o tiempo libre)
    std::atomic<int> silkWatch { -1 };   // instancia de Silk cuyo espectro se está mostrando

private:
    void run() override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { publishChain(); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { publishChain(); }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override { publishChain(); }
    void valueTreeRedirected (juce::ValueTree&) override { publishChain(); }
    void publishChain();
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree&);

    static constexpr int kMaxP = 64;
    std::atomic<float>* P[rack::kTypes][rack::kInstances][kMaxP] {};
    float v (rack::Type t, int i, int p) const { auto* a = P[(int) t][i][p]; return a ? a->load() : 0.f; }
    void processSlot (const rack::Slot&, float* L, float* R, int n, double bpm);

    // DSP: un juego por instancia
    dn::InputStage input; dn::OutputStage output;
    dn::Preamp1073 pre[rack::kInstances]; dn::Exciter hx[rack::kInstances]; dn::NoiseReduction nr[rack::kInstances];
public:
    dn::PitchFix pf[rack::kInstances], ht[rack::kInstances];   // ht = URBAN TUNE (modo duro)
    std::atomic<float> grLim[rack::kInstances] {}, saAir[rack::kInstances] {}, saPres[rack::kInstances] {};   // SWEET AIR: dB que levanta cada banda ahora
    dn::SweetAir air[rack::kInstances];
    dn::ResoSmooth smo[rack::kInstances];   // SMOOTH
    dn::Smack smack[rack::kInstances]; std::atomic<float> skHit[rack::kInstances] {};   // SMACK!! (skHit: golpe más fuerte desde la última lectura)
    dn::Glass glass[rack::kInstances]; std::atomic<float> glGR[rack::kInstances] {};   // GLASS (glGR: pico retenido hasta que la pantalla lo lee)
    std::atomic<float> smGR[rack::kInstances] {}, smSpec[rack::kInstances][dn::ResoSmooth::NV] {}, smRed[rack::kInstances][dn::ResoSmooth::NV] {};   // SMOOTH: pantalla
    std::atomic<float> outGR { 0 }, clipL { 0 }, clipR { 0 };   // clipL/R: nivel en el clipper (antes del GAIN de OUTPUT)   // OUTPUT: reducción del clipper (dB, pico; la interfaz la consume)
    std::atomic<float> duckGR[rack::kInstances] {};   // TRIPLE SPACE: reducción actual de la reverb por DUCK (dB)
private:
    dn::SweetTrick sweet[rack::kInstances]; dn::DualComp dual[rack::kInstances]; dn::Silk silk[rack::kInstances]; dn::Echology echo[rack::kInstances]; dn::QuadBlend quad[rack::kInstances]; dn::Limiter lim[rack::kInstances]; dn::AnalogDoubler dbl[rack::kInstances];
    // want: forma de la IR pedida por el audio (DECAY + avanzados); gen sube con cada cambio y el hilo de la IR la genera
    struct Triple { dn::TripleSpaceWetEQ wet; dn::TripleSpaceDucker duck; std::unique_ptr<juce::dsp::Convolution> conv; dn::SpaceVerb verb; juce::SmoothedValue<float> gain;
                    std::atomic<float> want[20] { {1}, {1}, {1}, {1}, {1}, {1}, {0}, {1}, {1}, {0}, {1}, {1}, {1}, {1}, {1}, {1}, {0}, {0}, {0}, {0} }; std::atomic<int> gen { 0 }, loadedGen { -1 }; dn::TSShape pub; bool pubSet = false, wasAlgo = false; std::atomic<bool> used { false }; };
    Triple triple[rack::kInstances];
    juce::AudioBuffer<float> tsBuf, dryBuf, duckBuf;
    juce::SmoothedValue<float> outS[rack::kTypes][rack::kInstances];   // OUT GAIN de cada módulo

    // cadena publicada al hilo de audio sin bloqueos
    struct Spec { int n = 0; rack::Slot s[rack::kMaxChain]; };
    Spec specs[3]; std::atomic<int> published { 0 }; int active = 0, pendingFrom = -1; int writeIdx = 1;
    float xf = 1; int xfDir = 0; float xfStep = 0.002f;
    juce::CriticalSection publishLock;
    juce::MemoryBlock abOther; double sr = 48000; int blockSize = 512;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonatelloRackProcessor)
};
