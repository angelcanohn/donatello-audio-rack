// INPUT (ganancia + low cut + high cut) y OUTPUT (ganancia + medidores)
#pragma once
#include "Common.h"

namespace dn {

class InputStage
{
public:
    // pendientes de LOW CUT / HIGH CUT: 0 = 6 dB/oct (suave, curva de campana ancha) · 1 = 12 dB/oct · 2 = 24 dB/oct (Butterworth)
    static constexpr int kSlopeDb[3] = { 6, 12, 24 };
    static BiquadCoefs firstOrder (bool high, double f, double fs)
    {
        const double k = std::tan (kPi * f / fs); BiquadCoefs c; c.a1 = (k - 1) / (k + 1); c.a2 = 0; c.b2 = 0;
        if (high) { c.b0 = 1 / (1 + k); c.b1 = -c.b0; } else { c.b0 = k / (1 + k); c.b1 = c.b0; }
        return c;
    }
    // coeficientes de una sección de corte (también los usa la interfaz para dibujar la curva)
    static std::array<BiquadCoefs, 2> cut (bool high, double f, int slope, double fs, int& count)
    {
        const auto t = high ? BqType::HighPass : BqType::LowPass;
        if (slope <= 0) { count = 1; return { firstOrder (high, f, fs), BiquadCoefs() }; }
        if (slope == 1) { count = 1; return { makeBiquad (t, f, fs, 0.7071, 0), BiquadCoefs() }; }
        count = 2; return { makeBiquad (t, f, fs, 0.5412, 0), makeBiquad (t, f, fs, 1.3066, 0) };
    }
    void prepare (double sampleRate) { fs = sampleRate; g.setTime (0.03, fs); g.v = 1; lcMix.setTime (0.02, fs); hcMix.setTime (0.02, fs); lcF = hcF = -1; reset(); }
    void reset() { for (auto& c : lc) for (auto& b : c) b.reset(); for (auto& c : hc) for (auto& b : c) b.reset(); }
    void set (float gainDb, bool lcOn_, float lcHz, bool hcOn_, float hcHz, int lcSlope = 2, int hcSlope = 2)
    { gT = (float) dbToGain (gainDb); lcOn = lcOn_; hcOn = hcOn_; lcHzT = lcHz; hcHzT = hcHz; lcST = juce_clamp (lcSlope); hcST = juce_clamp (hcSlope); }
    void process (float* L, float* R, int n)
    {
        if (lcHzT != lcF || lcST != lcS) { lcF = lcHzT; lcS = lcST; const auto c = cut (true, lcF, lcS, fs, lcN); for (auto& ch : lc) { ch[0].c = c[0]; ch[1].c = c[1]; } }
        if (hcHzT != hcF || hcST != hcS) { hcF = std::min (hcHzT, (float) (fs * 0.45)); hcS = hcST; const auto c = cut (false, hcF, hcS, fs, hcN); for (auto& ch : hc) { ch[0].c = c[0]; ch[1].c = c[1]; } }
        const float lT = lcOn ? 1.f : 0.f, hT = hcOn ? 1.f : 0.f;
        const bool idle = std::fabs (g.v - gT) < 1e-6f && std::fabs (gT - 1) < 1e-6f && lcMix.v == 0 && lT == 0 && hcMix.v == 0 && hT == 0;
        if (idle) return;
        for (int i = 0; i < n; ++i)
        {
            const float gg = g.next (gT), lm = lcMix.next (lT), hm = hcMix.next (hT);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; float x = X[i] * gg;
                if (lm > 1e-5f) { float y = lc[c][0].process (x); if (lcN > 1) y = lc[c][1].process (y); x += (y - x) * lm; }
                if (hm > 1e-5f) { float y = hc[c][0].process (x); if (hcN > 1) y = hc[c][1].process (y); x += (y - x) * hm; }
                X[i] = x;
            }
        }
        if (lcMix.v < 1e-5f) lcMix.v = 0; if (hcMix.v < 1e-5f) hcMix.v = 0;
    }
private:
    static int juce_clamp (int s) { return s < 0 ? 0 : s > 2 ? 2 : s; }
    double fs = 48000; Smooth g, lcMix, hcMix; float gT = 1, lcHzT = 80, hcHzT = 20000, lcF = -1, hcF = -1; bool lcOn = false, hcOn = false;
    int lcST = 2, hcST = 2, lcS = -1, hcS = -1, lcN = 2, hcN = 2;
    std::array<std::array<Biquad, 2>, 2> lc, hc;
};

class OutputStage
{
public:
    void prepare (double sampleRate) { fs = sampleRate; g.setTime (0.03, fs); g.v = 1; }
    void set (float gainDb, bool on_) { gT = on_ ? (float) dbToGain (gainDb) : 1.f; }
    void process (float* L, float* R, int n, float& peakL, float& peakR)
    {
        float pl = 0, pr = 0;
        for (int i = 0; i < n; ++i) { const float gg = g.next (gT); L[i] *= gg; pl = std::max (pl, std::fabs (L[i])); if (R) { R[i] *= gg; pr = std::max (pr, std::fabs (R[i])); } }
        peakL = pl; peakR = R ? pr : pl;
    }
private:
    double fs = 48000; Smooth g; float gT = 1;
};

} // namespace dn
