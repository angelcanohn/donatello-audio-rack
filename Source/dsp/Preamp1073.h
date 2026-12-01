// PREAMP 1073 — preamplificador clase A con transformadores + EQ de 3 bandas al estilo Neve 1073
#pragma once
#include "Common.h"

namespace dn {

class Preamp1073
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; gS.setTime (0.03, fs); gS.v = 1; mixS.setTime (0.02, fs);
        hfLp.c = makeBiquad (BqType::LowPass, std::min (fs * 0.45, 28000.0), fs, 0.6, 0);        // ancho de banda del transformador de salida
        dcK = onePoleCoef (1.0 / (2 * kPi * 8), fs); lastEq = { 99, 99, 99 }; prepareCrossover(); reset();
    }
    void reset() { for (auto& c : f) for (auto& b : c) b.reset(); for (auto& c : xf) c.reset(); dc[0] = dc[1] = 0; hfLp.reset(); hf2 = hfLp; }
    // gain: 20–70 (40 = 0 dB, como la perilla roja del 1073) · low/mid/high: ±16 dB
    void set (bool on_, float gain, float low, float mid, float high) { on = on_; gT = gain; eqT = { low, mid, high }; }

    void process (float* L, float* R, int n)
    {
        if (! on && mixS.v < 1e-5f) { mixS.v = 0; return; }
        if (eqT != lastEq)
        {
            lastEq = eqT;
            const auto lo = makeBiquad (BqType::LowShelf, 110, fs, 0.7071, eqT[0]);
            const auto bump = makeBiquad (BqType::Peaking, 45, fs, 1.2, -eqT[0] * 0.18);            // el "bache" del shelf inductivo del 1073
            const auto md = makeBiquad (BqType::Peaking, 1600, fs, 0.9, eqT[1]);
            const auto hi = makeBiquad (BqType::HighShelf, 12000, fs, 0.7071, eqT[2]);
            for (auto& c : f) { c[0].c = lo; c[1].c = bump; c[2].c = md; c[3].c = hi; }
        }
        const float drive = (float) dbToGain (gT - 40), tgtMix = on ? 1.f : 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float g = gS.next (drive), mx = mixS.next (tgtMix);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; const float in = X[i];
                float x = in * g;
                // etapa clase A: asimétrica suave (armónicos pares) que aumenta con el nivel
                x = classA (x);
                // transformador: saturación simétrica sobre todo en graves (armónicos impares)
                const float lowBand = xf[c].process (x); x = x - lowBand + transformer (lowBand);
                dc[c] += (x - dc[c]) * dcK; x -= dc[c];
                x = (c ? hf2 : hfLp).process (x);
                for (auto& b : f[c]) x = b.process (x);
                X[i] = mx >= 1 ? x : in + (x - in) * mx;
            }
        }
    }
    static float classA (float x) { const float a = std::fabs (x); const float s = x / (1 + 0.18f * a + 0.02f * a * a); return s + 0.06f * s * s * (s > 0 ? 1.f : 0.6f) * 0.5f; }
    static float transformer (float x) { return std::tanh (x * 0.9f) / 0.9f; }

private:
    double fs = 48000; bool on = true; float gT = 40; std::array<float, 3> eqT { 0, 0, 0 }, lastEq {};
    Smooth gS, mixS; std::array<std::array<Biquad, 4>, 2> f; std::array<Biquad, 2> xf; Biquad hfLp, hf2; float dc[2] {}, dcK = 0;
public:
    void prepareCrossover() { for (auto& b : xf) b.c = makeBiquad (BqType::LowPass, 180, fs, 0.7071, 0); }
};

} // namespace dn
