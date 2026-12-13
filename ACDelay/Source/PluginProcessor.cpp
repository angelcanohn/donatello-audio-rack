#include "PluginProcessor.h"
#include "PluginEditor.h"

ACDelayProcessor::ACDelayProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ACDELAY", ac::buildLayout())
{
    for (int u = 0; u < ac::kUnits; ++u) { liveTime[u][0] = 0.25f; liveTime[u][1] = 0.25f; }
}

bool ACDelayProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return l.getMainInputChannelSet() == out;
}

void ACDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    engine.reset();
    pullParams();
}

double ACDelayProcessor::currentBpm() const
{
    const int base = vi (ac::mid ("tbase"));           // 0 BPM · 1 HOST · 2 MS
    if (base == 1) { const float h = hostBpm.load(); return h > 20.f ? (double) h : 120.0; }
    return (double) v (ac::mid ("bpm"));
}

void ACDelayProcessor::tapTempo()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && now - taps.back() > 2200.0) taps.clear();
    taps.push_back (now);
    if (taps.size() > 6) taps.erase (taps.begin());
    if (taps.size() < 2) return;

    // media de los intervalos y redondeo AL BPM más cercano (no a los ms más cercanos)
    double sum = 0; for (size_t i = 1; i < taps.size(); ++i) sum += taps[i] - taps[i - 1];
    const double interval = sum / (double) (taps.size() - 1) * 0.001;
    const double bpm = ac::tapToBpm (interval);

    if (auto* q = p (ac::mid ("bpm")))
    { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) bpm)); q->endChangeGesture(); }
    // al tocar TAP el usuario manda: salimos de HOST y pasamos a BPM propio
    if (vi (ac::mid ("tbase")) == 1)
        if (auto* q = p (ac::mid ("tbase")))
        { q->beginChangeGesture(); q->setValueNotifyingHost (0.f); q->endChangeGesture(); }
}

void ACDelayProcessor::pullParams()
{
    const int base = vi (ac::mid ("tbase"));
    const double bpm = currentBpm();
    shownBpm.store ((float) bpm);

    for (int u = 0; u < ac::kUnits; ++u)
    {
        ac::UnitParams P;
        P.on   = vb (ac::pid (u, "on"));
        P.mode = (ac::Mode) vi (ac::pid (u, "mode"));
        P.invL = vb (ac::pid (u, "invL"));
        P.invR = vb (ac::pid (u, "invR"));

        if (base == 2)   // MS: tiempos libres
        {
            P.timeL = v (ac::pid (u, "msL")) * 0.001f;
            P.timeR = v (ac::pid (u, "msR")) * 0.001f;
        }
        else             // BPM o HOST: divisiones musicales
        {
            P.timeL = (float) ac::divSeconds (vi (ac::pid (u, "divL")), bpm);
            P.timeR = (float) ac::divSeconds (vi (ac::pid (u, "divR")), bpm);
        }
        if (P.mode != ac::Mode::Dual) P.timeR = P.timeL;   // solo DUAL separa los dos lados

        P.feedback = v (ac::pid (u, "fb"));
        P.analog   = vi (ac::pid (u, "analog"));
        P.lofi     = vb (ac::pid (u, "lofi"));
        P.hpf      = v (ac::pid (u, "hpf"));
        P.lpf      = v (ac::pid (u, "lpf"));
        P.modDepth = v (ac::pid (u, "mdep"));
        P.modRate  = v (ac::pid (u, "mrate"));
        P.panDepth = v (ac::pid (u, "pdep"));
        P.panRate  = vb (ac::pid (u, "psync"))
                       ? (float) (1.0 / std::max (0.01, ac::divSeconds (vi (ac::pid (u, "pdiv")), bpm)))
                       : v (ac::pid (u, "prate"));
        P.panWave  = (ac::PanWave) vi (ac::pid (u, "pwave"));
        P.duck     = v (ac::pid (u, "duck"));
        P.send     = v (ac::pid (u, "send"));
        P.mix      = v (ac::pid (u, "mix"));

        engine.setUnit (u, P);
        liveTime[u][0].store (P.timeL);
        liveTime[u][1].store (P.timeR);
    }

    ac::MasterParams M;
    M.bypass = vb (ac::mid ("bypass"));
    M.dry    = v  (ac::mid ("dry"));
    M.wet    = v  (ac::mid ("wet"));
    M.output = v  (ac::mid ("out"));
    M.space  = (ac::Space) vi (ac::mid ("space"));
    M.size   = v  (ac::mid ("size"));
    engine.setMaster (M);
}

void ACDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) buffer.clear (c, 0, n);
    if (n <= 0 || nOut <= 0) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) if (*b > 20.0) hostBpm.store ((float) *b);

    pullParams();

    float* L = buffer.getWritePointer (0);
    float* R = nOut > 1 ? buffer.getWritePointer (1) : nullptr;
    if (R == nullptr)
    {
        // mono: procesamos en estéreo y volvemos a mezclar, para que ping-pong y dual sigan teniendo sentido
        std::vector<float> tmp ((size_t) n);
        std::memcpy (tmp.data(), L, sizeof (float) * (size_t) n);
        engine.process (L, tmp.data(), n);
        for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + tmp[(size_t) i]);
    }
    else engine.process (L, R, n);

    peakL.store (engine.outPeak (0));
    peakR.store (engine.outPeak (1));
}

juce::AudioProcessorEditor* ACDelayProcessor::createEditor() { return new ACDelayEditor (*this); }

void ACDelayProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void ACDelayProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ACDelayProcessor(); }
