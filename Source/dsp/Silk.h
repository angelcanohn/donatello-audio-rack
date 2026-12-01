// SILK — de-esser por ecualización dinámica: y = x − (1−g)·BP(x). Sin latencia, solo actúa cuando hay sibilancia.
#pragma once
#include "Common.h"

namespace dn {

class Silk
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        eA = k (0.0004); eR = k (0.012); gA = k (0.0006); gR = k (0.028); sm = k (0.02); hpA = (float) std::exp (-2 * kPi * 150 / fs);
        reset();
    }
    void reset() { for (auto& b : ap) b.reset(); det.reset(); bE = fE = hx = hy = 0; gr = 0; am = 0; li = 0; fCur = -1; }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setFreq (float hz) { fTarget = clampf (hz, 2000, 12000); }
    void setListen (bool l) { listen = l; }           // audición exclusiva de la banda
    void setOn (bool o) { on = o; }
    float getGR() const { return grM; }
    static double qFor (double f) { return 2.2 - 1.2 * std::log (f / 2000) / std::log (6.0); }   // ancho de banda automático

    void process (float* L, float* R, int n)
    {
        const float tA = on ? target : 0.f, tL = (on && listen) ? 1.f : 0.f; grM = 0;
        if (tA <= 0 && am < 1e-4f && tL <= 0 && li < 1e-4f && gr < 1e-3f) { am = li = 0; return; }   // 0 %: intacta
        const float fN = fCur < 0 ? fTarget : std::exp (std::log (fCur) + (std::log (fTarget) - std::log (fCur)) * 0.25f);
        if (std::fabs (fN - fCur) > 0.01f) { const double q = qFor (fN); const auto c = makeBiquad (BqType::BandPass, fN, fs, q, 0); ap[0].c = ap[1].c = c; det.c = makeBiquad (BqType::BandPass, fN, fs, q * 1.35, 0); fCur = fN; }
        const float aB = am + (tA - am) * 0.5f, thr = -5 - 13 * std::pow (aB, 0.8f), ratio = 2 + 4 * aB, cap = aB > 0 ? 3 + 9 * aB : 0, knee = 6, sl = 1 - 1 / ratio;
        for (int i = 0; i < n; ++i)
        {
            am += (tA - am) * sm; li += (tL - li) * sm;
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr);
            const float v = det.process (m); hy = hpA * (hy + m - hx); hx = m;
            const float ab = std::fabs (v), af = std::fabs (hy);
            bE += (ab - bE) * (ab > bE ? eA : eR); fE += (af - fE) * (af > fE ? eA : eR);
            float tgt = 0;
            if (bE > 3e-4f) { const float r = 20 * std::log10 (bE / (fE + 1e-9f)), ov = r - thr; tgt = ov <= -knee / 2 ? 0 : ov < knee / 2 ? sl * (ov + knee / 2) * (ov + knee / 2) / (2 * knee) : sl * ov; if (tgt > cap) tgt = cap; }
            gr += (tgt - gr) * (tgt > gr ? gA : gR); grM = std::max (grM, gr);
            const float g = std::pow (10.f, -gr / 20), k = 1 - g;
            const float pl = ap[0].process (xl), pr = ap[1].process (xr);
            const float yl = xl - k * pl, yr = xr - k * pr;
            L[i] = li > 1e-4f ? yl + (pl * 1.4f - yl) * li : yl;
            if (R) R[i] = li > 1e-4f ? yr + (pr * 1.4f - yr) * li : yr;
        }
    }

private:
    double fs = 48000; float target = 0.5f, fTarget = 6500, fCur = -1; bool on = true, listen = false;
    float eA, eR, gA, gR, sm, hpA, bE, fE, hx, hy, gr, am, li, grM = 0;
    std::array<Biquad, 2> ap; Biquad det;
};

} // namespace dn
