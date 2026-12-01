// INPUT (ganancia + low cut + high cut) y OUTPUT (ganancia + medidores)
#pragma once
#include "Common.h"

namespace dn {

class InputStage
{
public:
    void prepare (double sampleRate) { fs = sampleRate; g.setTime (0.03, fs); g.v = 1; lcMix.setTime (0.02, fs); hcMix.setTime (0.02, fs); lcF = hcF = -1; reset(); }
    void reset() { for (auto& c : lc) for (auto& b : c) b.reset(); for (auto& c : hc) for (auto& b : c) b.reset(); }
    void set (float gainDb, bool lcOn_, float lcHz, bool hcOn_, float hcHz) { gT = (float) dbToGain (gainDb); lcOn = lcOn_; hcOn = hcOn_; lcHzT = lcHz; hcHzT = hcHz; }
    void process (float* L, float* R, int n)
    {
        if (lcHzT != lcF) { lcF = lcHzT; for (auto& c : lc) { c[0].c = makeBiquad (BqType::HighPass, lcF, fs, 0.5412, 0); c[1].c = makeBiquad (BqType::HighPass, lcF, fs, 1.3066, 0); } }   // Butterworth 24 dB/oct
        if (hcHzT != hcF) { hcF = std::min (hcHzT, (float) (fs * 0.45)); for (auto& c : hc) { c[0].c = makeBiquad (BqType::LowPass, hcF, fs, 0.5412, 0); c[1].c = makeBiquad (BqType::LowPass, hcF, fs, 1.3066, 0); } }
        const float lT = lcOn ? 1.f : 0.f, hT = hcOn ? 1.f : 0.f;
        const bool idle = std::fabs (g.v - gT) < 1e-6f && std::fabs (gT - 1) < 1e-6f && lcMix.v == 0 && lT == 0 && hcMix.v == 0 && hT == 0;
        if (idle) return;
        for (int i = 0; i < n; ++i)
        {
            const float gg = g.next (gT), lm = lcMix.next (lT), hm = hcMix.next (hT);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; float x = X[i] * gg;
                if (lm > 1e-5f) { const float y = lc[c][1].process (lc[c][0].process (x)); x += (y - x) * lm; }
                if (hm > 1e-5f) { const float y = hc[c][1].process (hc[c][0].process (x)); x += (y - x) * hm; }
                X[i] = x;
            }
        }
        if (lcMix.v < 1e-5f) lcMix.v = 0; if (hcMix.v < 1e-5f) hcMix.v = 0;
    }
private:
    double fs = 48000; Smooth g, lcMix, hcMix; float gT = 1, lcHzT = 80, hcHzT = 20000, lcF = -1, hcF = -1; bool lcOn = false, hcOn = false;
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
