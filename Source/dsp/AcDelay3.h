// DELAY del rack — tres unidades del motor de AC Delay (ACEngine.h) con la plomería del módulo:
// serial o paralelo, ducking total, mezcla de los ecos y ganancia de salida.
// Sin reverb propio: en el rack eso lo hace SPACE.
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
        gA = onePoleCoef (0.015, fs);  gR = onePoleCoef (0.180, fs);
        wk = onePoleCoef (0.020, fs);
        reset();
    }
    void reset()
    {
        for (auto& u : unit) u.reset();
        env = 0; tdG = 1; wetS = -1.f;
    }
    void setUnit (int i, const ac::UnitParams& p) { unit[i].set (p); }
    void setGlobal (bool serialMode, bool totalDuckOn, float totalDuckPct, float wetPct, bool moduleOn)
    {
        serial = serialMode; tdOn = totalDuckOn;
        tdDepth = clampf (totalDuckPct, 0.f, 100.f) * 0.20f;
        wetT = clampf (wetPct, 0.f, 100.f) * 0.01f;
        on = moduleOn;
        if (wetS < 0) wetS = wetT;
    }

    // Suma los ecos a la señal. El directo no se toca: así el módulo no puede mover el volumen base.
    void process (float* L, float* R, int n)
    {
        if (! on) return;
        if ((int) wl.size() < n) { wl.assign ((size_t) n, 0.f); wr.assign ((size_t) n, 0.f); sl.assign ((size_t) n, 0.f); sr.assign ((size_t) n, 0.f); al.assign ((size_t) n, 0.f); ar.assign ((size_t) n, 0.f); }
        std::fill (wl.begin(), wl.begin() + n, 0.f);
        std::fill (wr.begin(), wr.begin() + n, 0.f);

        if (! serial)
        {
            for (auto& u : unit) u.process (L, R, wl.data(), wr.data(), nullptr, n);
        }
        else
        {
            // en serie cada unidad recibe el directo más lo que han dejado las anteriores
            std::memcpy (sl.data(), L, sizeof (float) * (size_t) n);
            std::memcpy (sr.data(), R, sizeof (float) * (size_t) n);
            for (auto& u : unit)
            {
                std::fill (al.begin(), al.begin() + n, 0.f);
                std::fill (ar.begin(), ar.begin() + n, 0.f);
                u.process (sl.data(), sr.data(), al.data(), ar.data(), nullptr, n);
                for (int i = 0; i < n; ++i)
                {
                    wl[(size_t) i] += al[(size_t) i]; wr[(size_t) i] += ar[(size_t) i];
                    sl[(size_t) i] = L[i] + wl[(size_t) i]; sr[(size_t) i] = R[i] + wr[(size_t) i];
                }
            }
        }

        for (int i = 0; i < n; ++i)
        {
            const float a = std::max (std::fabs (L[i]), std::fabs (R[i]));
            env += (a - env) * (a > env ? envA : envR);
            float g = 1.f;
            if (tdOn || tdG < 0.9999f)
            {
                const float lv = 20.f * std::log10 (env + 1e-9f);
                const float act = lv <= -50.f ? 0.f : (lv >= -24.f ? 1.f : (lv + 50.f) / 26.f);
                const float t = tdOn ? std::pow (10.f, -tdDepth * act / 20.f) : 1.f;
                tdG += (t - tdG) * (t < tdG ? gA : gR);
                g = tdG;
            }
            wetS += (wetT - wetS) * wk;
            const float k = g * wetS;
            auto lim = [] (float x) { const float b = std::fabs (x); return b <= 0.9f ? x : (x < 0 ? -1.f : 1.f) * (0.9f + 0.1f * std::tanh ((b - 0.9f) / 0.1f)); };
            L[i] += lim (wl[(size_t) i] * k);
            R[i] += lim (wr[(size_t) i] * k);
        }
    }

private:
    ac::Unit unit[kU];
    std::vector<float> wl, wr, sl, sr, al, ar;
    double fs = 48000;
    bool on = true, serial = false, tdOn = false;
    float env = 0, tdG = 1, tdDepth = 5, wetT = 1.f, wetS = -1.f;
    float envA = 0.01f, envR = 0.01f, gA = 0.01f, gR = 0.01f, wk = 0.02f;
};

} // namespace dn
