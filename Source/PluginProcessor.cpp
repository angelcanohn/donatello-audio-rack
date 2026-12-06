#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace rack;

juce::AudioProcessorValueTreeState::ParameterLayout DonatelloRackProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    for (const auto& T : catalog())
        for (int i = 0; i < (T.unique ? 1 : kInstances); ++i)
            for (const auto& d : T.params)
            {
                const juce::ParameterID id { pid (T.type, i, d.id), 1 };
                const juce::String name = juce::String (T.name) + (T.unique ? "" : " " + juce::String (i + 1)) + juce::String::fromUTF8 (" · ") + d.name;
                if (d.isBool) v.push_back (std::make_unique<juce::AudioParameterBool> (id, name, d.def > 0.5f));
                else if (d.choiceSet >= 0) v.push_back (std::make_unique<juce::AudioParameterChoice> (id, name, echoTimes (d.choiceSet), (int) d.def));
                else v.push_back (std::make_unique<juce::AudioParameterFloat> (id, name, juce::NormalisableRange<float> (d.min, d.max, d.step, d.skew), d.def));
            }
    return { v.begin(), v.end() };
}

DonatelloRackProcessor::DonatelloRackProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Donatello TripleSpace IR"), apvts (*this, nullptr, "RACK", createLayout())
{
    for (const auto& T : catalog())
        for (int i = 0; i < (T.unique ? 1 : kInstances); ++i)
            for (size_t p = 0; p < T.params.size() && p < (size_t) kMaxP; ++p) P[(int) T.type][i][p] = apvts.getRawParameterValue (pid (T.type, i, T.params[p].id));
    for (auto& t : triple) t.conv = std::make_unique<juce::dsp::Convolution> (juce::dsp::Convolution::NonUniform { 2048 });
    chainTree(); ensureOutput();
    apvts.state.addListener (this);
    publishChain();
    startThread (juce::Thread::Priority::low);
}
DonatelloRackProcessor::~DonatelloRackProcessor() { apvts.state.removeListener (this); stopThread (3000); }

bool DonatelloRackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet(), i = l.getMainInputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && (i == o || i == juce::AudioChannelSet::mono());
}

// ---------------------------------------------------------------- cadena
juce::ValueTree DonatelloRackProcessor::chainTree() { return apvts.state.getOrCreateChildWithName ("CHAIN", nullptr); }

std::vector<Slot> DonatelloRackProcessor::getChain()
{
    std::vector<Slot> out; auto c = chainTree();
    for (int i = 0; i < c.getNumChildren(); ++i) { auto m = c.getChild (i); out.push_back ({ (Type) (int) m["type"], (int) m["inst"] }); }
    return out;
}

int DonatelloRackProcessor::freeInstance (Type t)
{
    auto ch = getChain(); if (info (t).unique) { for (auto& s : ch) if (s.type == t) return -1; return 0; }
    for (int i = 0; i < kInstances; ++i) { bool used = false; for (auto& s : ch) if (s.type == t && s.inst == i) used = true; if (! used) return i; }
    return -1;
}

void DonatelloRackProcessor::resetInstance (Type t, int inst)
{
    for (const auto& d : info (t).params) if (auto* p = param (t, inst, d.id)) p->setValueNotifyingHost (p->getDefaultValue());
}

bool DonatelloRackProcessor::addModule (Type t, int position)
{
    if (! info (t).available || t == Type::Input || t == Type::Output) return false;
    const int inst = freeInstance (t); if (inst < 0) return false;
    resetInstance (t, inst);
    juce::ValueTree m ("M"); m.setProperty ("type", (int) t, nullptr).setProperty ("inst", inst, nullptr);
    auto c = chainTree(); c.addChild (m, juce::jlimit (0, lastMovable(), position), nullptr); return true;
}

bool DonatelloRackProcessor::duplicateModule (int position)
{
    auto c = chainTree(); if (position < 0 || position >= c.getNumChildren()) return false;
    const Type t = (Type) (int) c.getChild (position)["type"]; if (t == Type::Output) return false; const int src = c.getChild (position)["inst"];
    const int inst = freeInstance (t); if (inst < 0) return false;
    for (const auto& d : info (t).params) if (auto* a = param (t, src, d.id)) if (auto* b = param (t, inst, d.id)) b->setValueNotifyingHost (a->getValue());
    juce::ValueTree m ("M"); m.setProperty ("type", (int) t, nullptr).setProperty ("inst", inst, nullptr);
    c.addChild (m, position + 1, nullptr); return true;
}

bool DonatelloRackProcessor::isFixed (int position) { auto c = chainTree(); return position >= 0 && position < c.getNumChildren() && (int) c.getChild (position)["type"] == (int) Type::Output; }
int DonatelloRackProcessor::lastMovable() { auto c = chainTree(); const int n = c.getNumChildren(); return n > 0 && isFixed (n - 1) ? n - 1 : n; }
void DonatelloRackProcessor::removeModule (int position) { auto c = chainTree(); if (position >= 0 && position < c.getNumChildren() && ! isFixed (position)) c.removeChild (position, nullptr); }
void DonatelloRackProcessor::moveModule (int from, int to)
{
    auto c = chainTree(); if (from < 0 || from >= c.getNumChildren() || isFixed (from)) return;
    c.moveChild (from, juce::jlimit (0, juce::jmax (0, lastMovable() - 1), to), nullptr);
}
/* OUTPUT fijo: exactamente uno, siempre al final (sesiones viejas sin OUTPUT reciben uno neutro a 0 dB) */
void DonatelloRackProcessor::ensureOutput()
{
    auto c = chainTree(); int found = -1;
    for (int i = c.getNumChildren(); --i >= 0;) if ((int) c.getChild (i)["type"] == (int) Type::Output) { if (found < 0) found = i; else { c.removeChild (i, nullptr); --found; } }
    if (found < 0) { juce::ValueTree m ("M"); m.setProperty ("type", (int) Type::Output, nullptr).setProperty ("inst", 0, nullptr); c.addChild (m, -1, nullptr); }
    else if (found != c.getNumChildren() - 1) c.moveChild (found, c.getNumChildren() - 1, nullptr);
}

void DonatelloRackProcessor::publishChain()
{
    const juce::ScopedLock sl (publishLock);
    const int act = active, pub = published.load(); int w = 0; while (w == act || w == pub) ++w;
    Spec& s = specs[w]; s.n = 0;
    auto ch = getChain();
    for (auto& t : triple) t.used = false;
    for (auto& x : ch) if (s.n < kMaxChain && info (x.type).available) { s.s[s.n++] = x; if (x.type == Type::Triple) triple[x.inst].used = true; }
    published.store (w); notify();
    int lat = 0; for (int k = 0; k < s.n; ++k) lat += s.s[k].type == Type::NoiseRed ? dn::NoiseReduction::latency() : s.s[k].type == Type::Smooth ? dn::ResoSmooth::latency() : s.s[k].type == Type::Glass ? dn::Glass::latencyFor (sr) : s.s[k].type == Type::PitchFix || s.s[k].type == Type::HardTune ? dn::PitchFix::latency() : s.s[k].type == Type::Limiter ? dn::Limiter::latency() : s.s[k].type == Type::Quad ? dn::QuadBlend::latency() : s.s[k].type == Type::Exciter ? dn::Exciter::latency() : 0;
    if (lat != getLatencySamples()) setLatencySamples (lat);   // el DAW compensa la latencia de PITCH FIX / NOISE REDUCTION / QUAD BLEND
}

// ---------------------------------------------------------------- audio
void DonatelloRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; blockSize = samplesPerBlock;
    input.prepare (sr); output.prepare (sr);
    for (int i = 0; i < kInstances; ++i)
    {
        pre[i].prepare (sr); hx[i].prepare (sr); air[i].prepare (sr); smo[i].prepare (sr); glass[i].prepare (sr); smack[i].prepare (sr); nr[i].prepare (sr); pf[i].prepare (sr);
        sweet[i].prepare (sr); dual[i].prepare (sr); quad[i].prepare (sr); lim[i].prepare (sr); dbl[i].prepare (sr); ht[i].prepare (sr); silk[i].prepare (sr); echo[i].prepare (sr);
        triple[i].wet.prepare (sr, (int) (sr * 0.26)); triple[i].duck.prepare (sr); triple[i].conv->prepare ({ sr, (juce::uint32) samplesPerBlock, 2 }); triple[i].verb.prepare (sr, samplesPerBlock); triple[i].gain.reset (sr, 0.03); triple[i].gain.setCurrentAndTargetValue (0); triple[i].loadedGen = -1;
    }
    tsBuf.setSize (2, samplesPerBlock); dryBuf.setSize (2, samplesPerBlock); duckBuf.setSize (2, samplesPerBlock);
    for (auto& t : outS) for (auto& o : t) { o.reset (sr, 0.03); o.setCurrentAndTargetValue (1); }
    xfStep = (float) (1.0 / (0.012 * sr)); notify();
    publishChain();   // la latencia de GLASS depende de la frecuencia de muestreo
}

void DonatelloRackProcessor::run()
{
    while (! threadShouldExit())
    {
        for (int i = 0; i < kInstances; ++i)
        {
            auto& t = triple[i]; if (! t.used || sr <= 0) continue;
            const int g = t.gen.load(); if (g == t.loadedGen.load()) continue;
            dn::TSShape X; X.k = t.want[0]; X.w[0] = t.want[1]; X.w[1] = t.want[2]; X.w[2] = t.want[3]; X.size = t.want[4]; X.er = t.want[5]; X.dist = t.want[6]; X.lo = t.want[7]; X.hi = t.want[8];
            for (int q = 0; q < 3; ++q) { X.dk[q] = t.want[10 + q]; X.sz[q] = t.want[13 + q]; X.pre[q] = t.want[16 + q]; }
            std::vector<float> L, R; dn::tsImpulse (sr, X, L, R);
            juce::AudioBuffer<float> ir (2, (int) L.size()); ir.copyFrom (0, 0, L.data(), (int) L.size()); ir.copyFrom (1, 0, R.data(), (int) R.size());
            t.conv->loadImpulseResponse (std::move (ir), sr, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
            t.loadedGen = g;
        }
        wait (120);
    }
}

double DonatelloRackProcessor::echoSeconds (int inst, int e, double bpm) const
{
    if (const float fr = v (Type::Echo, inst, 11 + e * 8 + 7); fr >= 20.f) return juce::jlimit (0.02, 2.0, fr / 1000.0);   // FREE TIME (ms) del avanzado
    const auto& t = echoTimes (e).getReference ((int) v (Type::Echo, inst, 4 + e));
    if (t.endsWith (" ms")) return t.getDoubleValue() / 1000.0;
    if (t.endsWith (" s")) return t.getDoubleValue();
    const double beat = 60.0 / juce::jlimit (20.0, 400.0, bpm); const int q = t.fromFirstOccurrenceOf ("/", false, false).getIntValue();
    double s = beat * 4.0 / juce::jmax (1, q); if (t.endsWithChar ('T')) s *= 2.0 / 3.0; if (t.endsWithChar ('D')) s *= 1.5; return juce::jlimit (0.02, 2.0, s);
}

void DonatelloRackProcessor::SpecFifo::push (const float* L, const float* R, int n)
{
    int s1, z1, s2, z2; fifo.prepareToWrite (n, s1, z1, s2, z2);
    for (int i = 0; i < z1; ++i) buf[(size_t) (s1 + i)] = R ? 0.5f * (L[i] + R[i]) : L[i];
    for (int i = 0; i < z2; ++i) buf[(size_t) (s2 + i)] = R ? 0.5f * (L[z1 + i] + R[z1 + i]) : L[z1 + i];
    fifo.finishedWrite (z1 + z2);
}
int DonatelloRackProcessor::SpecFifo::pull (float* dst, int max)
{
    int s1, z1, s2, z2; fifo.prepareToRead (std::min (max, fifo.getNumReady()), s1, z1, s2, z2);
    std::copy (buf.begin() + s1, buf.begin() + s1 + z1, dst); std::copy (buf.begin() + s2, buf.begin() + s2 + z2, dst + z1); fifo.finishedRead (z1 + z2); return z1 + z2;
}

dn::SweetSettings DonatelloRackProcessor::sweetSettings (int i) const
{
    const auto t = Type::Sweet; dn::SweetSettings S; S.amt = v (t, i, 1) / 100.f;
    S.lcOn = v (t, i, 2) > 0.5f; S.lc = v (t, i, 3); S.lcSl = juce::roundToInt (v (t, i, 4)); S.hcOn = v (t, i, 5) > 0.5f; S.hc = v (t, i, 6); S.hcSl = juce::roundToInt (v (t, i, 7));
    for (int k = 0; k < 6; ++k) { auto& b = S.b[(size_t) k]; const int o = 8 + k * 5; b.on = v (t, i, o) > 0.5f; b.type = juce::roundToInt (v (t, i, o + 1)); b.f = v (t, i, o + 2); b.g = v (t, i, o + 3); b.q = v (t, i, o + 4);
                                  const int d = 38 + k * 3; b.dyn = v (t, i, d) > 0.5f; b.range = v (t, i, d + 1); b.thr = v (t, i, d + 2); }
    S.atk = v (t, i, 56); S.rel = v (t, i, 57); S.autoThr = v (t, i, 58) > 0.5f;
    return S;
}

void DonatelloRackProcessor::processSlot (const Slot& s, float* L, float* R, int n, double bpm)
{
    const int i = s.inst; auto on = [&] { return v (s.type, i, 0) > 0.5f; };
    struct OutGain { DonatelloRackProcessor& p; const Slot& s; float* L; float* R; int n; bool active;
        ~OutGain()
        {
            const auto& I = info (s.type); if (I.unique || juce::String (I.params.back().id) != "out") return;
            auto& sm = p.outS[(int) s.type][s.inst]; sm.setTargetValue (active ? juce::Decibels::decibelsToGain (p.v (s.type, s.inst, (int) I.params.size() - 1)) : 1.f);
            if (! sm.isSmoothing() && std::abs (sm.getCurrentValue() - 1.f) < 1e-6f) return;
            for (int k = 0; k < n; ++k) { const float g = sm.getNextValue(); L[k] *= g; if (R) R[k] *= g; }
        } } og { *this, s, L, R, n, v (s.type, i, 0) > 0.5f };
    switch (s.type)
    {
        case Type::Preamp: pre[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3), v (s.type, i, 4)); pre[i].process (L, R, n); break;
        case Type::PitchFix: pf[i].set (on(), (int) v (s.type, i, 3), (int) v (s.type, i, 4), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 5), v (s.type, i, 6)); pf[i].process (L, R, n); break;
        case Type::Exciter: hx[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), juce::roundToInt (v (s.type, i, 3)), v (s.type, i, 4)); hx[i].process (L, R, n); hxDrive[i] = hx[i].getDriveLevel(); hxIn[i] = hx[i].getInputPeak(); break;
        case Type::SweetAir: { air[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3)); air[i].process (L, R, n); const float a = air[i].getAirBoostDb(), b = air[i].getPresenceBoostDb(); if (a > saAir[i].load()) saAir[i] = a; if (b > saPres[i].load()) saPres[i] = b; break; }
        case Type::Smack: { smack[i].set (on(), juce::roundToInt (v (s.type, i, 1)), v (s.type, i, 2), v (s.type, i, 3), v (s.type, i, 4), v (s.type, i, 5), v (s.type, i, 6), v (s.type, i, 7), v (s.type, i, 8)); smack[i].process (L, R, n); const float h = smack[i].getHit(); if (h > skHit[i].load()) skHit[i] = h; break; }
        case Type::Glass: { glass[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3)); glass[i].process (L, R, n); const float g = glass[i].getGR(); if (g > glGR[i].load()) glGR[i] = g; break; }
        case Type::Smooth:
        {
            smo[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3), v (s.type, i, 4), v (s.type, i, 5), v (s.type, i, 6) > 0.5f, v (s.type, i, 7) > 0.5f, v (s.type, i, 8));
            smo[i].process (L, R, n);
            { const float g = smo[i].getReductionDb(); if (g > smGR[i].load()) smGR[i] = g; }
            const auto& sp = smo[i].spectrumDb(); const auto& rd = smo[i].reductionDb();
            for (int b = 0; b < dn::ResoSmooth::NV; ++b) { smSpec[i][b] = sp[(size_t) b]; if (rd[(size_t) b] > smRed[i][b].load()) smRed[i][b] = rd[(size_t) b]; }
            break;
        }
        case Type::NoiseRed: nr[i].set (on(), v (s.type, i, 1)); nr[i].process (L, R, n); nrRed[i] = nr[i].getReductionDb(); break;
        case Type::Sweet:
            if (sweetWatch.load() == i) sweetPreFifo[i].push (L, R, n);
            sweet[i].setOn (on()); sweet[i].setAmount (v (s.type, i, 1)); sweet[i].setEq (sweetSettings (i)); sweet[i].process (L, R, n);
            if (sweetWatch.load() == i) sweetFifo[i].push (L, R, n);
            for (int k = 0; k < 6; ++k) sweetDyn[i][k] = sweet[i].dynOff[k];
            break;
        case Type::Dual:  { dn::DualComp::Adv a; a.fetOn = v (s.type, i, 2) > 0.5f; a.fetIn = v (s.type, i, 3); a.ratio = juce::jlimit (0, 4, juce::roundToInt (v (s.type, i, 4))); a.atkMs = v (s.type, i, 5); a.relMs = v (s.type, i, 6);
                            a.optoOn = v (s.type, i, 7) > 0.5f; a.peak = v (s.type, i, 8); a.limit = v (s.type, i, 9) > 0.5f; a.emph = 0; a.scHp = v (s.type, i, 11); a.makeup = false; a.gain = v (s.type, i, 13); /* EMPHASIS y AUTO MAKEUP retirados · GAIN manual */ dual[i].setAdvanced (a); }
                          { auto rms = [&] { double q = 0; for (int k = 0; k < n; ++k) q += (double) L[k] * L[k] + (R ? (double) R[k] * R[k] : (double) L[k] * L[k]); return (float) (10 * std::log10 (q / (2.0 * n) + 1e-12)); };   // nivel para los VU (IN / OUT)
                            dcIn[i] = rms(); dual[i].setOn (on()); dual[i].setAmount (v (s.type, i, 1)); dual[i].process (L, R, n); dcOut[i] = rms(); }
                          grFet[i] = dual[i].getFetGR(); grOpto[i] = dual[i].getOptoGR(); break;
        case Type::Silk:
            if (silkWatch.load() == i) silkFifo[i].push (L, R, n);
            { dn::Silk::Adv a; a.thr = v (s.type, i, 6); a.range = v (s.type, i, 7) < 0 ? -1.f : v (s.type, i, 7); a.bw = v (s.type, i, 8); a.atkMs = v (s.type, i, 9); a.relMs = v (s.type, i, 10); a.wide = v (s.type, i, 11) > 0.5f; a.holdMs = v (s.type, i, 12); silk[i].setAdvanced (a); }
            silk[i].setOn (on()); silk[i].setAmount (v (s.type, i, 1)); silk[i].setFreq (v (s.type, i, 2)); silk[i].setListen (v (s.type, i, 3) > 0.5f); silk[i].setMode (v (s.type, i, 4) > 0.5f ? 1 : 0); silk[i].setMix (v (s.type, i, 5)); silk[i].process (L, R, n); { const float g = silk[i].getRealGR(); if (g > grSilk[i].load()) grSilk[i] = g; if (g > grSilkA[i].load()) grSilkA[i] = g; } break;   // pico retenido hasta que la pantalla lo lee: no se pierde ninguna S
        case Type::Triple:
        {
            auto& t = triple[i];
            {   // forma de la IR: DECAY + ROOM/PLATE/HALL + SIZE + ER + DISTANCE + LOW/HIGH DECAY (índices 4 y 9…16)
                dn::TSShape X; X.k = v (s.type, i, 4); X.w[0] = v (s.type, i, 9) / 100.0; X.w[1] = v (s.type, i, 10) / 100.0; X.w[2] = v (s.type, i, 11) / 100.0;
                X.size = v (s.type, i, 12) / 100.0; X.er = v (s.type, i, 13) / 100.0; X.dist = v (s.type, i, 14) / 100.0; X.lo = v (s.type, i, 15) / 100.0; X.hi = v (s.type, i, 16) / 100.0;
                for (int q = 0; q < 3; ++q) { if (v (s.type, i, 18 + q) < 0.5f) X.w[q] = 0; X.dk[q] = v (s.type, i, 21 + q); X.pre[q] = v (s.type, i, 24 + q) / 1000.0; X.sz[q] = v (s.type, i, 27 + q) / 100.0; }   // capas ROOM/PLATE/HALL
                if (! t.pubSet || X != t.pub)
                {
                    const bool onlyK = t.pubSet && std::abs (X.k - t.pub.k) < 0.005 && [&] { dn::TSShape Y = X; Y.k = t.pub.k; return Y == t.pub; }();
                    if (! onlyK) { t.pub = X; t.pubSet = true; const float w[20] = { (float) X.k, (float) X.w[0], (float) X.w[1], (float) X.w[2], (float) X.size, (float) X.er, (float) X.dist, (float) X.lo, (float) X.hi, 0,
                                                           (float) X.dk[0], (float) X.dk[1], (float) X.dk[2], (float) X.sz[0], (float) X.sz[1], (float) X.sz[2], (float) X.pre[0], (float) X.pre[1], (float) X.pre[2], 0 }; for (int q = 0; q < 20; ++q) t.want[q] = w[q]; ++t.gen; notify(); }
                }
                else if (t.loadedGen.load() < 0) notify();
                if (tsAlgo || v (s.type, i, 50) > 0.5f) t.verb.set (X);
            }
            const float wet = on() ? dn::TripleSpaceWetEQ::wetGain (v (s.type, i, 1)) : 0.f; t.gain.setTargetValue (wet);
            if (wet <= 0 && ! t.gain.isSmoothing() && t.gain.getCurrentValue() < 1e-6f) break;
            { std::array<dn::TripleSpaceWetEQ::EqBand, 4> eb; for (int k = 0; k < 4; ++k) { const int o = 30 + k * 5; eb[(size_t) k].on = v (s.type, i, o) > 0.5f; eb[(size_t) k].type = juce::roundToInt (v (s.type, i, o + 1)); eb[(size_t) k].f = v (s.type, i, o + 2); eb[(size_t) k].g = v (s.type, i, o + 3); eb[(size_t) k].q = v (s.type, i, o + 4); } t.wet.setEq (eb); }
            t.wet.setPreDelayMs (v (s.type, i, 2)); t.wet.setTone (v (s.type, i, 3)); t.wet.setCuts (v (s.type, i, 5), v (s.type, i, 6));
            t.duck.setAmount (v (s.type, i, 7)); t.duck.setRelease (v (s.type, i, 8));
            float* s0 = tsBuf.getWritePointer (0); float* s1 = tsBuf.getWritePointer (1);
            float* dk = duckBuf.getWritePointer (0);
            const bool algo = tsAlgo || v (s.type, i, 50) > 0.5f;   // selector CLASSIC / NEW
            if (algo != t.wasAlgo) { t.wasAlgo = algo; if (algo) t.verb.reset(); else t.conv->reset(); }   // al cambiar, el motor que entra arranca limpio
            if (algo)
            {   // motor nuevo: envío mono (mismo de-esser, EQ y pre-delay) → reverb algorítmica estéreo
                float* snd = duckBuf.getWritePointer (1);
                for (int k = 0; k < n; ++k) { const float l = L[k], r = R ? R[k] : L[k]; dk[k] = t.duck.next (0.5f * (std::abs (l) + std::abs (r))); snd[k] = t.wet.process (l, r); }
                t.verb.process (snd, s0, s1, n);
            }
            else
            {
                for (int k = 0; k < n; ++k) { const float l = L[k], r = R ? R[k] : L[k]; dk[k] = t.duck.next (0.5f * (std::abs (l) + std::abs (r))); s0[k] = t.wet.process (l, r); s1[k] = s0[k]; }
                juce::dsp::AudioBlock<float> blk (tsBuf.getArrayOfWritePointers(), 2, (size_t) n); t.conv->process (juce::dsp::ProcessContextReplacing<float> (blk));
            }
            if (const float wd = v (s.type, i, 17); wd != 100.f) { const float sw = wd / 100.f; for (int k = 0; k < n; ++k) { const float m = 0.5f * (s0[k] + s1[k]), d = 0.5f * (s0[k] - s1[k]) * sw; s0[k] = m + d; s1[k] = m - d; } }   // WIDTH (solo la húmeda)
            for (int k = 0; k < n; ++k) { const float g = t.gain.getNextValue() * dk[k]; L[k] += s0[k] * g; if (R) R[k] += s1[k] * g; }   // DUCK solo sobre la húmeda
            duckGR[i] = (float) -dn::gainToDb (t.duck.gain());
            break;
        }
        case Type::Echo:
        {
            const double b = v (s.type, i, 7) > 0.5f ? bpm : (double) v (s.type, i, 8);
            const int tone = juce::roundToInt (v (s.type, i, 42));   // TONE: 0 Clean · 1 Analog · 2 Tape (se suma a lo de cada motor)
            for (int e = 0; e < 3; ++e) { const int o = 11 + e * 8; dn::Echology::Adv a; const float fb = v (s.type, i, o); a.fb = fb < 0 ? -1.f : fb / 100.f; a.modDepth = v (s.type, i, o + 1); a.modRate = v (s.type, i, o + 2);
                                          a.analog = v (s.type, i, o + 3); a.lofi = v (s.type, i, o + 4); a.hpf = v (s.type, i, o + 5); a.lpf = v (s.type, i, o + 6);
                                          if (tone == 1) a.analog = std::max (a.analog, 45.f);
                                          if (tone == 2) { a.analog = std::max (a.analog, 70.f); if (a.modDepth < 14.f) { a.modDepth = 14.f; a.modRate = 0.55f; } a.lpf = std::min (a.lpf, 9000.f); }
                                          echo[i].setAdvanced (e, a); echo[i].setDuck (e, v (s.type, i, 38 + e)); }
            echo[i].setGlobal (v (s.type, i, 41) > 0.5f, v (s.type, i, 43) > 0.5f, v (s.type, i, 44), v (s.type, i, 45) / 100.f);
            echo[i].setOn (on()); echo[i].setCuts (v (s.type, i, 9), v (s.type, i, 10)); for (int e = 0; e < 3; ++e) { echo[i].setAmount (e, v (s.type, i, 35 + e) > 0.5f ? v (s.type, i, 1 + e) : 0.f); echo[i].setTime (e, (float) echoSeconds (i, e, b)); }
            echo[i].process (L, R, n); break;
        }
        case Type::Quad:
            quad[i].setOn (on()); quad[i].setLevels (v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3), v (s.type, i, 4), v (s.type, i, 5)); quad[i].setDrive (v (s.type, i, 6)); quad[i].process (L, R, n);
            for (int e = 0; e < 4; ++e) { const float g = quad[i].getGR (e); if (g > grQuad[i][e].load()) grQuad[i][e] = g; }   // pico desde la última lectura de la interfaz
            break;
        case Type::HardTune: ht[i].setHard (true, 120.f * std::pow (1.f - v (s.type, i, 1) / 100.f, 2.f));   // ROBOT 100 % = escalón inmediato · 0 % = 120 ms
            ht[i].set (on(), (int) v (s.type, i, 2), (int) v (s.type, i, 3), v (s.type, i, 4), 100, 50, 0); ht[i].process (L, R, n); break;
        case Type::Doubler: dbl[i].setOn (on()); dbl[i].setMix (v (s.type, i, 1)); dbl[i].setWidth (v (s.type, i, 2)); dbl[i].setTiming (v (s.type, i, 3)); dbl[i].setDrift (v (s.type, i, 4));
                            dbl[i].setSpeed (v (s.type, i, 5)); dbl[i].setWarmth (v (s.type, i, 6)); dbl[i].process (L, R, n); break;
        case Type::Limiter: { lim[i].set (on(), v (s.type, i, 1), v (s.type, i, 2), v (s.type, i, 3), v (s.type, i, 4) > 0.5f); lim[i].process (L, R, n); const float g = lim[i].getGRDb(); if (g > grLim[i].load()) grLim[i] = g; break; }
        case Type::Output: { float pl, pr; output.set (v (s.type, 0, 1), on(), v (s.type, 0, 2) > 0.5f, juce::roundToInt (v (s.type, 0, 3)), v (s.type, 0, 4)); { const float gq = output.getGRDb(); if (gq > outGR.load()) outGR = gq; } output.process (L, R, n, pl, pr); outL = std::max (pl, outL.load() * 0.92f); outR = std::max (pr, outR.load() * 0.92f); clipL = std::max (output.clipPkL, clipL.load() * 0.92f); clipR = std::max (output.clipPkR, clipR.load() * 0.92f); break; }
        default: break;
    }
}

void DonatelloRackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int total = buffer.getNumSamples(); if (total == 0) return;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, total);
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (auto b = pos->getBpm()) hostBpm = *b;
    const double bpm = hostBpm.load();
    if (tsBuf.getNumSamples() < total) { tsBuf.setSize (2, total, false, false, true); dryBuf.setSize (2, total, false, false, true); duckBuf.setSize (2, total, false, false, true); }

    for (int off = 0; off < total; off += blockSize)
    {
        const int n = std::min (blockSize, total - off);
        float* L = buffer.getWritePointer (0) + off; float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) + off : nullptr;

        // INPUT (siempre primero)
        input.set (v (Type::Input, 0, 0), v (Type::Input, 0, 1) > 0.5f, v (Type::Input, 0, 2), v (Type::Input, 0, 3) > 0.5f, v (Type::Input, 0, 4), juce::roundToInt (v (Type::Input, 0, 5)), juce::roundToInt (v (Type::Input, 0, 6))); input.process (L, R, n);
        float il = 0, ir = 0; for (int k = 0; k < n; ++k) { il = std::max (il, std::abs (L[k])); if (R) ir = std::max (ir, std::abs (R[k])); }
        inL = std::max (il, inL.load() * 0.92f); inR = std::max (R ? ir : il, inR.load() * 0.92f);
        {
            if (! R) ir = il; if (il > inPkL.load()) inPkL = il; if (ir > inPkR.load()) inPkR = ir;
            double qL = 0, qR = 0; for (int k = 0; k < n; ++k) { qL += (double) L[k] * L[k]; qR += R ? (double) R[k] * R[k] : (double) L[k] * L[k]; }
            const float a = 1.f - std::exp (-(float) n / (0.3f * (float) juce::jmax (8000.0, (double) sr)));
            rmsAccL += a * ((float) (qL / n) - rmsAccL); rmsAccR += a * ((float) (qR / n) - rmsAccR);
            inRmsL = std::sqrt (std::max (0.f, rmsAccL)); inRmsR = std::sqrt (std::max (0.f, rmsAccR));
        }

        // cambio de cadena: fundido hacia la señal directa, cambio, y fundido de vuelta (sin clics)
        const int pub = published.load();
        if (pub != active && xfDir == 0) xfDir = -1;
        const bool fading = xfDir != 0 || xf < 1;
        if (fading) { dryBuf.copyFrom (0, 0, L, n); if (R) dryBuf.copyFrom (1, 0, R, n); }

        const Spec& sp = specs[active];
        for (int k = 0; k < sp.n; ++k) processSlot (sp.s[k], L, R, n, bpm);

        if (fading)
        {
            const float* dL = dryBuf.getReadPointer (0); const float* dR = dryBuf.getReadPointer (1);
            for (int k = 0; k < n; ++k)
            {
                xf = juce::jlimit (0.f, 1.f, xf + xfDir * xfStep);
                L[k] = dL[k] + (L[k] - dL[k]) * xf; if (R) R[k] = dR[k] + (R[k] - dR[k]) * xf;
            }
            if (xfDir < 0 && xf <= 0) { active = published.load(); xfDir = 1; }
            else if (xfDir > 0 && xf >= 1) xfDir = 0;
        }
        bool hasOut = false; for (int k = 0; k < sp.n; ++k) if (sp.s[k].type == Type::Output) hasOut = true;
        if (! hasOut) { outL = inL.load(); outR = inR.load(); }
    }
}

// ---------------------------------------------------------------- estado, presets, A/B
juce::ValueTree DonatelloRackProcessor::captureState() { auto s = apvts.copyState(); s.setProperty ("preset", currentPreset, nullptr); return s; }
void DonatelloRackProcessor::restoreState (const juce::ValueTree& t)
{
    if (! t.hasType (apvts.state.getType())) return;
    apvts.state.removeListener (this); apvts.replaceState (t); apvts.state.addListener (this);
    currentPreset = t.getProperty ("preset", "Default").toString();
    { auto c = chainTree(); for (int i = c.getNumChildren(); --i >= 0;) { const int ty = (int) c.getChild (i)["type"]; if (ty <= 0 || ty >= kTypes || ! info ((Type) ty).available) c.removeChild (i, nullptr); } }   // módulos retirados
    ensureOutput();
    publishChain();
    if (auto* ed = dynamic_cast<juce::Component*> (getActiveEditor())) ed->postCommandMessage (1);
}
void DonatelloRackProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = captureState().createXml()) copyXmlToBinary (*x, d); }
void DonatelloRackProcessor::setStateInformation (const void* data, int size) { if (auto x = getXmlFromBinary (data, size)) restoreState (juce::ValueTree::fromXml (*x)); }

juce::File DonatelloRackProcessor::presetFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Donatello").getChildFile ("Audio Rack").getChildFile ("Presets");
    f.createDirectory(); return f;
}
juce::StringArray DonatelloRackProcessor::presetNames() const
{
    juce::StringArray n { "Default" };
    for (auto& f : presetFolder().findChildFiles (juce::File::findFiles, false, "*.donnierack")) n.addIfNotAlreadyThere (f.getFileNameWithoutExtension());
    n.sortNatural(); n.move (n.indexOf ("Default"), 0); return n;
}
bool DonatelloRackProcessor::savePreset (const juce::String& name)
{
    if (name.trim().isEmpty()) return false; currentPreset = name.trim();
    auto x = captureState().createXml(); return x && x->writeTo (presetFolder().getChildFile (currentPreset + ".donnierack"));
}
bool DonatelloRackProcessor::loadPreset (const juce::String& name)
{
    if (name == "Default") { loadDefault(); return true; }
    auto x = juce::XmlDocument::parse (presetFolder().getChildFile (name + ".donnierack")); if (! x) return false;
    auto t = juce::ValueTree::fromXml (*x); t.setProperty ("preset", name, nullptr); restoreState (t); return true;
}
void DonatelloRackProcessor::loadDefault()
{
    for (auto* p : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) r->setValueNotifyingHost (r->getDefaultValue());
    chainTree().removeAllChildren (nullptr); ensureOutput(); currentPreset = "Default";
}
void DonatelloRackProcessor::toggleAB()
{
    juce::MemoryBlock now; getStateInformation (now);
    if (abOther.isEmpty()) abOther = now; else setStateInformation (abOther.getData(), (int) abOther.getSize());
    abOther = now; abIsB = ! abIsB;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DonatelloRackProcessor(); }
