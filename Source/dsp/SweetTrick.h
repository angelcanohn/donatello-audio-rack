// SWEET TRICK — truco del Pultec EQP-1A: realce y atenuación simultáneos en graves (100 Hz) y agudos (10 kHz)
#pragma once
#include "Common.h"

namespace dn {

class SweetTrick
{
public:
    // tipo, frecuencia, ganancia máx (dB, ×AMOUNT), Q
    struct Band { BqType t; double f, g, q; };
    static constexpr std::array<Band, 6> kBands {{
        { BqType::LowShelf, 100, 7.0, 0.7071 }, { BqType::Peaking, 55, 2.2, 0.9 }, { BqType::LowShelf, 28, -4.5, 0.7071 },
        { BqType::Peaking, 320, -2.8, 0.75 }, { BqType::Peaking, 10000, 6.0, 0.55 }, { BqType::HighShelf, 14000, -4.5, 0.7071 } }};

    void prepare (double sampleRate) { fs = sampleRate; sm.setTime (0.02, fs); if (compTable.empty()) { compTable.resize (401); for (int i = 0; i <= 400; ++i) compTable[i] = (float) compensationDb (i / 400.0); } reset(); }
    void reset() { for (auto& ch : f) for (auto& b : ch) b.reset(); sm.v = 0; lastA = -1; }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setOn (bool o) { on = o; }

    // respuesta (dB) del conjunto a AMOUNT a (0–1), sin compensación
    static double responseDb (double a, double f, double fs = 48000)
    {
        double s = 0; for (auto& b : kBands) s += biquadMagDb (makeBiquad (b.t, b.f, fs, b.q, b.g * a), f, fs); return s;
    }
    // compensación automática de volumen: media ponderada de la curva (30 Hz – 16 kHz), menos peso al sub
    static double compensationDb (double a)
    {
        double sw = 0, sv = 0;
        for (int i = 0; i < 64; ++i) { const double f = 30 * std::pow (16000.0 / 30, i / 63.0); double w = 1; if (f < 120) w = std::pow (f / 120, 1.6); if (f > 2000) w *= 1.5; sw += w; sv += w * responseDb (a, f); }
        return -sv / sw;
    }

    void process (float* L, float* R, int n)
    {
        const float tgt = on ? target : 0.f;
        if (tgt <= 0 && sm.v < 1e-6f) { sm.v = 0; return; }                 // 0 %: señal intacta (no se toca el búfer)
        for (int o = 0; o < n; o += 32)
        {
            const int m = std::min (32, n - o);
            float a = sm.v; for (int i = 0; i < m; ++i) a = sm.next (tgt);
            if (std::fabs (a - lastA) > 1e-5f) updateCoefs (a);
            for (int i = o; i < o + m; ++i)
            {
                float l = L[i], r = R ? R[i] : 0.f;
                for (int b = 0; b < 6; ++b) { l = f[0][b].process (l); if (R) r = f[1][b].process (r); }
                L[i] = l * comp; if (R) R[i] = r * comp;
            }
        }
    }

private:
    void updateCoefs (float a)
    {
        for (int b = 0; b < 6; ++b) { const auto c = makeBiquad (kBands[b].t, kBands[b].f, fs, kBands[b].q, kBands[b].g * a); f[0][b].c = c; f[1][b].c = c; }
        const float x = a * 400; const int i = std::min (399, (int) x); comp = (float) dbToGain (a > 0 ? compTable[i] + (compTable[i + 1] - compTable[i]) * (x - i) : 0.0); lastA = a;
    }
    double fs = 48000; Smooth sm; float target = 0.5f, lastA = -1, comp = 1; bool on = true;
    std::array<std::array<Biquad, 6>, 2> f; std::vector<float> compTable;
};

} // namespace dn
