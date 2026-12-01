// NOISE REDUCTION — reducción espectral con estimación automática del ruido (estadística de mínimos) y ganancia Wiener suavizada.
// Latencia fija de 1024 muestras (se informa al DAW, que la compensa).
#pragma once
#include "Common.h"
#include "FFT.h"

namespace dn {

class NoiseReduction
{
public:
    static constexpr int N = 1024, H = 256, B = N / 2 + 1;
    static int latency() { return N; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; fft.init (N); win.resize (N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (2 * (float) kPi * (float) i / (float) N));   // √Hann (análisis y síntesis)
        for (int c = 0; c < 2; ++c) { in[c].assign (N, 0); out[c].assign (N * 2, 0); dl[c].assign (N, 0); }
        noise.assign (B, 1e-9f); smooth.assign (B, 0); gPrev.assign (B, 1); pPrev.assign (B, 0); gain.assign (B, 1);
        riseK = std::pow (10.f, 4.f / 10 * (float) H / (float) fs);          // el mínimo puede subir 4 dB/s (si el ruido de fondo cambia)
        mixS.setTime (0.05, fs); reset();
    }
    void reset() { for (int c = 0; c < 2; ++c) { std::fill (in[c].begin(), in[c].end(), 0.f); std::fill (out[c].begin(), out[c].end(), 0.f); std::fill (dl[c].begin(), dl[c].end(), 0.f); }
                   pos = 0; dpos = 0; frames = 0; std::fill (noise.begin(), noise.end(), 1e-9f); std::fill (gPrev.begin(), gPrev.end(), 1.f); mixS.v = 0; }
    void set (bool on_, float amountPct, float sensPct) { on = on_; amt = clampf (amountPct / 100.f, 0, 1); sens = clampf (sensPct / 100.f, 0, 1); }
    float getReductionDb() const { return redDb; }
    const std::vector<float>& noiseFloor() const { return noise; }

    void process (float* L, float* R, int n)
    {
        const float tgt = on ? amt : 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float mv = mixS.next (tgt > 0 ? 1.f : 0.f);
            for (int c = 0; c < 2; ++c)
            {
                float* X = c ? R : L; if (! X) continue; const float x = X[i];
                in[c][(size_t) pos] = x;
                const float delayed = dl[c][(size_t) dpos]; dl[c][(size_t) dpos] = x;                 // camino directo con la misma latencia
                const float wet = out[c][(size_t) pos];
                X[i] = mv <= 0 ? delayed : mv >= 1 ? wet : delayed + (wet - delayed) * mv;
                out[c][(size_t) pos] = 0;
            }
            dpos = (dpos + 1) % N;
            pos = (pos + 1) % N;
            if (++hopCount >= H) { hopCount = 0; frame (R != nullptr); }
        }
    }

private:
    void frame (bool stereo)
    {
        const int chs = stereo ? 2 : 1; std::complex<float> X[2][N];
        for (int c = 0; c < chs; ++c) { for (int i = 0; i < N; ++i) X[c][i] = in[c][(size_t) ((pos + i) % N)] * win[(size_t) i]; fft.forward (X[c]); }
        const float maxRed = 4 + 26 * amt;                    // 4–30 dB de reducción máxima
        const float floorG = std::pow (10.f, -maxRed / 20), over = 1.2f + 2.3f * sens; ++frames;
        float sumIn = 0, sumOut = 0;
        for (int k = 0; k < B; ++k)
        {
            float p = 0; for (int c = 0; c < chs; ++c) p += std::norm (X[c][k]); p /= (float) chs;
            smooth[(size_t) k] = frames < 3 ? p : 0.85f * smooth[(size_t) k] + 0.15f * p;
            float& nz = noise[(size_t) k]; nz = frames < 3 ? smooth[(size_t) k] : (smooth[(size_t) k] < nz ? smooth[(size_t) k] : nz * riseK);
            const float post = p / (nz * over + 1e-12f);
            const float prior = 0.97f * gPrev[(size_t) k] * gPrev[(size_t) k] * pPrev[(size_t) k] / (nz * over + 1e-12f) + 0.03f * std::max (post - 1, 0.f);
            float g = prior / (1 + prior); g = std::max (g, floorG);
            gain[(size_t) k] = g; gPrev[(size_t) k] = g; pPrev[(size_t) k] = p; sumIn += p; sumOut += p * g * g;
        }
        // suavizado en frecuencia (evita el "ruido musical")
        for (int k = 1; k < B - 1; ++k) gs[k] = 0.25f * gain[(size_t) k - 1] + 0.5f * gain[(size_t) k] + 0.25f * gain[(size_t) k + 1];
        gs[0] = gain[0]; gs[B - 1] = gain[(size_t) B - 1];
        redDb = 10 * std::log10 ((sumOut + 1e-12f) / (sumIn + 1e-12f));
        for (int c = 0; c < chs; ++c)
        {
            for (int k = 0; k < B; ++k) { X[c][k] *= gs[k]; if (k > 0 && k < N / 2) X[c][N - k] = std::conj (X[c][k]); }
            fft.inverse (X[c]);
            for (int i = 0; i < N; ++i) out[c][(size_t) ((pos + i) % N)] += X[c][i].real() * win[(size_t) i] * 0.5f;
        }
    }
    double fs = 48000; FFT fft; std::vector<float> win, noise, smooth, gPrev, pPrev, gain; float gs[B] {};
    std::vector<float> in[2], out[2], dl[2]; int pos = 0, dpos = 0, hopCount = 0; long frames = 0;
    bool on = true; float amt = 0.5f, sens = 0.5f, riseK = 1, redDb = 0; Smooth mixS;
};

} // namespace dn
