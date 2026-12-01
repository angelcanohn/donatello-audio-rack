#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat; using APB = juce::AudioParameterBool; using APC = juce::AudioParameterChoice;
static juce::NormalisableRange<float> pct() { return { 0.f, 100.f, 0.1f }; }

const juce::StringArray& DonatelloRackProcessor::echoTimeChoices (int e)
{
    static const juce::StringArray T[3] = { { "60 ms", "80 ms", "100 ms", "120 ms", "150 ms", "1/32", "1/16T", "1/16" },
                                           { "1/16", "1/8T", "1/8", "1/8D", "150 ms", "200 ms", "250 ms", "300 ms", "375 ms" },
                                           { "1/8D", "1/4T", "1/4", "1/4D", "1/2", "375 ms", "500 ms", "750 ms", "1 s" } };
    return T[e];
}

juce::AudioProcessorValueTreeState::ParameterLayout DonatelloRackProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    auto id = [] (const char* s) { return juce::ParameterID { s, 1 }; };
    v.push_back (std::make_unique<APF> (id ("inGain"), "Input Gain", juce::NormalisableRange<float> (-20, 20, 0.1f), 0.f));
    v.push_back (std::make_unique<APB> (id ("stOn"), "Sweet Trick On", true));  v.push_back (std::make_unique<APF> (id ("st"), "Sweet Trick Amount", pct(), 0.f));
    v.push_back (std::make_unique<APB> (id ("dcOn"), "Dual Comp On", true));    v.push_back (std::make_unique<APF> (id ("dc"), "Dual Comp Amount", pct(), 0.f));
    v.push_back (std::make_unique<APB> (id ("skOn"), "Silk On", true));         v.push_back (std::make_unique<APF> (id ("sk"), "Silk Amount", pct(), 0.f));
    v.push_back (std::make_unique<APF> (id ("skF"), "Silk Frequency", juce::NormalisableRange<float> (2000, 12000, 10, 0.5f), 6500.f));
    v.push_back (std::make_unique<APB> (id ("skListen"), "Silk Listen", false));
    v.push_back (std::make_unique<APB> (id ("tsOn"), "Triple Space On", true)); v.push_back (std::make_unique<APF> (id ("ts"), "Triple Space Amount", pct(), 0.f));
    v.push_back (std::make_unique<APF> (id ("tsPre"), "Pre-Delay", juce::NormalisableRange<float> (0, 250, 1), 100.f));
    v.push_back (std::make_unique<APF> (id ("tsTone"), "Tone", juce::NormalisableRange<float> (-100, 100, 1), 0.f));
    v.push_back (std::make_unique<APF> (id ("tsDec"), "Decay", juce::NormalisableRange<float> (0.25f, 2.5f, 0.01f), 1.f));
    v.push_back (std::make_unique<APB> (id ("ecOn"), "Echology On", true));
    const char* en[3] = { "Slapback", "Stereo", "Long" }; const int defT[3] = { 2, 2, 2 };
    for (int e = 0; e < 3; ++e)
    {
        v.push_back (std::make_unique<APF> (id (("ec" + std::to_string (e + 1)).c_str()), juce::String (en[e]) + " Amount", pct(), 0.f));
        v.push_back (std::make_unique<APC> (id (("ecT" + std::to_string (e + 1)).c_str()), juce::String (en[e]) + " Time", echoTimeChoices (e), defT[e]));
    }
    v.push_back (std::make_unique<APB> (id ("ecSync"), "Echology Host Sync", true));
    v.push_back (std::make_unique<APF> (id ("ecBpm"), "Echology Tap BPM", juce::NormalisableRange<float> (40, 240, 0.1f), 120.f));
    v.push_back (std::make_unique<APF> (id ("outGain"), "Output Gain", juce::NormalisableRange<float> (-24, 12, 0.1f), 0.f));
    return { v.begin(), v.end() };
}

DonatelloRackProcessor::DonatelloRackProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("TripleSpace IR"), apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int e = 0; e < 3; ++e) { ecA[e] = apvts.getRawParameterValue ("ec" + juce::String (e + 1)); ecT[e] = apvts.getRawParameterValue ("ecT" + juce::String (e + 1)); }
    startThread (juce::Thread::Priority::low);
}
DonatelloRackProcessor::~DonatelloRackProcessor() { stopThread (2000); }

bool DonatelloRackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet(), i = l.getMainInputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && (i == o || i == juce::AudioChannelSet::mono());
}

void DonatelloRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    sweet.prepare (sr); dual.prepare (sr); silk.prepare (sr); echo.prepare (sr); tsWet.prepare (sr, (int) (sr * 0.26));
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 }; tsConv.prepare (spec);
    tsBuf.setSize (2, samplesPerBlock); tsDecayLoaded = -1; notify();
    for (auto* s : { &tsGain, &inGain, &outGain }) s->reset (sr, 0.03);
    tsGain.setCurrentAndTargetValue (0); inGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("inGain"))); outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
}

void DonatelloRackProcessor::run()
{
    while (! threadShouldExit())
    {
        const float k = tsDecayWanted.load();
        if (std::abs (k - tsDecayLoaded.load()) > 0.005f && sr > 0)
        {
            std::vector<float> L, R; dn::tsImpulse (sr, k, L, R);
            juce::AudioBuffer<float> ir (2, (int) L.size()); ir.copyFrom (0, 0, L.data(), (int) L.size()); ir.copyFrom (1, 0, R.data(), (int) R.size());
            // JUCE hace el fundido cruzado entre la IR vieja y la nueva (sin clics)
            tsConv.loadImpulseResponse (std::move (ir), sr, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
            tsDecayLoaded = k;
        }
        wait (150);
    }
}

double DonatelloRackProcessor::echoSeconds (int e, double bpm) const
{
    const auto& t = echoTimeChoices (e).getReference ((int) ecT[e]->load());
    if (t.endsWith (" ms")) return t.getDoubleValue() / 1000.0;
    if (t.endsWith (" s")) return t.getDoubleValue();
    const double beat = 60.0 / juce::jlimit (20.0, 400.0, bpm); const int q = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();
    double s = beat * 4.0 / juce::jmax (1, q); if (t.endsWithChar ('T')) s *= 2.0 / 3.0; if (t.endsWithChar ('D')) s *= 1.5; return juce::jlimit (0.02, 2.0, s);
}

void DonatelloRackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(); if (n == 0) return;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono → estéreo
    float* L = buffer.getWritePointer (0); float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) hostBpm = *b;
    const double bpm = p ("ecSync") > 0.5f ? hostBpm.load() : (double) p ("ecBpm");

    inGain.setTargetValue (juce::Decibels::decibelsToGain (p ("inGain")));
    if (inGain.isSmoothing() || std::abs (inGain.getTargetValue() - 1.f) > 1e-6f) for (int i = 0; i < n; ++i) { const float g = inGain.getNextValue(); L[i] *= g; if (R) R[i] *= g; }

    sweet.setOn (p ("stOn") > .5f); sweet.setAmount (p ("st")); sweet.process (L, R, n);
    dual.setOn (p ("dcOn") > .5f); dual.setAmount (p ("dc")); dual.process (L, R, n); mFetGR = dual.getFetGR(); mOptoGR = dual.getOptoGR();
    silk.setOn (p ("skOn") > .5f); silk.setAmount (p ("sk")); silk.setFreq (p ("skF")); silk.setListen (p ("skListen") > .5f); silk.process (L, R, n); mSilkGR = silk.getGR();

    // Triple Space: directo intacto + convolución del envío filtrado
    tsDecayWanted = p ("tsDec"); if (std::abs (tsDecayWanted.load() - tsDecayLoaded) > 0.005f) notify();
    const float wet = p ("tsOn") > .5f ? dn::TripleSpaceWetEQ::wetGain (p ("ts")) : 0.f; tsGain.setTargetValue (wet);
    if (wet > 0 || tsGain.isSmoothing() || tsGain.getCurrentValue() > 1e-6f)
    {
        tsWet.setPreDelayMs (p ("tsPre")); tsWet.setTone (p ("tsTone"));
        if (tsBuf.getNumSamples() < n) tsBuf.setSize (2, n, false, false, true);
        float* s0 = tsBuf.getWritePointer (0); float* s1 = tsBuf.getWritePointer (1);
        for (int i = 0; i < n; ++i) { s0[i] = tsWet.process (L[i], R ? R[i] : L[i]); s1[i] = s0[i]; }
        juce::dsp::AudioBlock<float> blk (tsBuf.getArrayOfWritePointers(), 2, (size_t) n); tsConv.process (juce::dsp::ProcessContextReplacing<float> (blk));
        for (int i = 0; i < n; ++i) { const float g = tsGain.getNextValue(); L[i] += s0[i] * g; if (R) R[i] += s1[i] * g; }
    }

    echo.setOn (p ("ecOn") > .5f);
    for (int e = 0; e < 3; ++e) { echo.setAmount (e, ecA[e]->load()); echo.setTime (e, (float) echoSeconds (e, bpm)); }
    echo.process (L, R, n);

    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
    float pl = 0, pr = 0;
    for (int i = 0; i < n; ++i) { const float g = outGain.getNextValue(); L[i] *= g; pl = std::max (pl, std::abs (L[i])); if (R) { R[i] *= g; pr = std::max (pr, std::abs (R[i])); } }
    mOutL = std::max (pl, mOutL.load() * 0.9f); mOutR = std::max (R ? pr : pl, mOutR.load() * 0.9f);
}

void DonatelloRackProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void DonatelloRackProcessor::setStateInformation (const void* data, int size) { if (auto x = getXmlFromBinary (data, size)) if (x->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*x)); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DonatelloRackProcessor(); }
