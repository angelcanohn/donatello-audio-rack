// DIMENSION X (módulo del rack) — tres unidades idénticas del motor H-Delay (ACEngine.h)
// con ruteo paralelo o serie, ducking total, mezcla global, soporte seguro mono/estéreo y medidor L/R.
// Sin reverb propio: en el rack eso lo hace SPACE (y cada unidad tiene su propio BLUR / DISTANCE).
#pragma once
#include "ACEngine.h"
#include <vector>
#include <cstring>

namespace dn {

class AcDelay3
{
public:
    static constexpr int kU = ac::kUnits;

    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        for (auto& u : unit) u.prepare (sampleRate);
        const int n = std::max (16, maxBlock);
        wl.assign ((size_t) n, 0.f); wr.assign ((size_t) n, 0.f);
        sl.assign ((size_t) n, 0.f); sr.assign ((size_t) n, 0.f);
        al.assign ((size_t) n, 0.f); ar.assign ((size_t) n, 0.f);
        envA = onePoleCoef (0.006, fs); envR = onePoleCoef (0.060, fs);
        gA   = onePoleCoef (0.015, fs); gR   = onePoleCoef (0.180, fs);
        wk   = onePoleCoef (0.020, fs);
        reset();
    }
    void reset()
    {
        for (auto& u : unit) u.reset();
        env = 0; tdG = 1; wetS = -1.f;
        pkL = pkR = 0.f;
    }
    void setUnit (int i, const ac::UnitParams& p) { unit[i].set (p); }
    void setGlobal (bool serialMode, bool totalDuckOn, float totalDuckPct, float wetPct, bool moduleOn)
    {
        serial = serialMode; tdOn = totalDuckOn;
        tdDepth = clampf (totalDuckPct, 0.f, 100.f) * 0.20f;
        wetT = clampf (wetPct, 0.f, 100.f) * 0.01f;
        on = moduleOn;
        if (wetS < 0.f) wetS = wetT;
    }

    // Suma los ecos a la señal. El directo no se toca: así el módulo no puede mover el volumen base.
    // Seguro también en pistas mono (R == nullptr).
    void process (float* L, float* R, int n, bool playing = false, double ppqStart = 0.0)
    {
        if (! on)
        {
            float pL = 0.f, pR = 0.f;
            for (int i = 0; i < n; ++i) { pL = std::max (pL, std::fabs (L[i])); if (R) pR = std::max (pR, std::fabs (R[i])); }
            pkL = pL; pkR = R ? pR : pL;
            return;
        }
        if ((int) wl.size() < n)
        {
            wl.assign ((size_t) n, 0.f); wr.assign ((size_t) n, 0.f);
            sl.assign ((size_t) n, 0.f); sr.assign ((size_t) n, 0.f);
            al.assign ((size_t) n, 0.f); ar.assign ((size_t) n, 0.f);
        }
        std::fill (wl.begin(), wl.begin() + n, 0.f);
        std::fill (wr.begin(), wr.begin() + n, 0.f);

        const float* inR = R ? R : L;
        if (! serial)
        {
            for (auto& u : unit) u.process (L, inR, wl.data(), wr.data(), nullptr, n, playing, ppqStart);
        }
        else
        {
            // en serie cada unidad recibe el directo más lo que han dejado las anteriores
            std::memcpy (sl.data(), L, sizeof (float) * (size_t) n);
            std::memcpy (sr.data(), inR, sizeof (float) * (size_t) n);
            for (auto& u : unit)
            {
                std::fill (al.begin(), al.begin() + n, 0.f);
                std::fill (ar.begin(), ar.begin() + n, 0.f);
                u.process (sl.data(), sr.data(), al.data(), ar.data(), nullptr, n, playing, ppqStart);
                for (int i = 0; i < n; ++i)
                {
                    wl[(size_t) i] += al[(size_t) i]; wr[(size_t) i] += ar[(size_t) i];
                    sl[(size_t) i] = L[i] + wl[(size_t) i]; sr[(size_t) i] = inR[i] + wr[(size_t) i];
                }
            }
        }

        const bool needDuck = tdOn || (tdG < 0.9999f);
        float pL = 0.f, pR = 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float xL = L[i], xR = R ? R[i] : xL;
            float g = 1.f;
            if (needDuck)
            {
                const float a = std::max (std::fabs (xL), std::fabs (xR));
                env += (a - env) * (a > env ? envA : envR);
                const float lv  = 20.f * std::log10 (env + 1e-9f);
                const float act = lv <= -50.f ? 0.f : (lv >= -24.f ? 1.f : (lv + 50.f) / 26.f);
                const float t   = tdOn ? std::pow (10.f, -tdDepth * act / 20.f) : 1.f;
                tdG += (t - tdG) * (t < tdG ? gA : gR);
                g = tdG;
            }
            wetS += (wetT - wetS) * wk;
            const float k = g * wetS;
            auto lim = [] (float x) { const float b = std::fabs (x); return b <= 0.9f ? x : (x < 0.f ? -1.f : 1.f) * (0.9f + 0.1f * std::tanh ((b - 0.9f) / 0.1f)); };
            L[i] = xL + lim (wl[(size_t) i] * k);
            pL = std::max (pL, std::fabs (L[i]));
            if (R)
            {
                R[i] = xR + lim (wr[(size_t) i] * k);
                pR = std::max (pR, std::fabs (R[i]));
            }
        }
        pkL = pL; pkR = R ? pR : pL;
    }

    float lastPeakL() const { return pkL; }
    float lastPeakR() const { return pkR; }

private:
    ac::Unit unit[kU];
    std::vector<float> wl, wr, sl, sr, al, ar;
    double fs = 48000;
    bool on = true, serial = false, tdOn = false;
    float env = 0, tdG = 1, tdDepth = 5, wetT = 1.f, wetS = -1.f;
    float envA = 0.01f, envR = 0.01f, gA = 0.01f, gR = 0.01f, wk = 0.02f;
    float pkL = 0.f, pkR = 0.f;
};

} // namespace dn
