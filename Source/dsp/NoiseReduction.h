// NOISE SUPPRESSOR — supresor de ruido de una sola perilla (estilo "NS"):
//  · mide solo el ruido de fondo en 32 bandas (estadística de mínimos, se adapta en ~1–2 s, sin "aprender" a mano;
//    las notas sostenidas largas no cuentan como ruido: así no se baja la voz a mitad de una nota)
//  · cada banda actúa como un expansor suave: si en esa banda hay poco más que ruido, baja; si hay voz, queda intacta
//  · no hay compuerta de banda ancha: nunca silencia la voz, solo baja el ruido que queda entre y debajo de ella
//  · ganancias suavizadas en tiempo (abre al instante, cierra en ~120 ms) y en frecuencia: sin "ruido musical"
//  · AMOUNT 0–100 %: profundidad (0–30 dB) y cuánto margen sobre el ruido exige para dejar pasar
// Latencia fija de 1024 muestras (se informa al DAW, que la compensa). AMOUNT 0 / apagado = señal retrasada exacta.
#pragma once
#include "Common.h"
#include "FFT.h"
#include <array>
#include <algorithm>

namespace dn {

class NoiseReduction
{
public:
    static inline float kBias = 2.0f;
    static constexpr int N = 1024, H = 256, B = N / 2 + 1, NB = 32, U = 8;
    static int latency() { return N; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; fft.init (N); win.resize (N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (2 * (float) kPi * (float) i / (float) N));
        // bandas logarítmicas de 60 Hz a 18 kHz (la primera recoge todo lo de abajo, la última todo lo de arriba)
        for (int b = 0; b <= NB; ++b) { const double f = 60.0 * std::pow (18000.0 / 60.0, (double) b / NB); edge[(size_t) b] = std::clamp ((int) std::lround (f / fs * N), 1, B - 1); }
        edge[0] = 0;
        for (int b = 1; b <= NB; ++b) edge[(size_t) b] = std::max (edge[(size_t) b], edge[(size_t) b - 1] + 1);
        edge[NB] = B;
        for (int k = 0; k < B; ++k) { int b = 0; while (b < NB - 1 && k >= edge[(size_t) b + 1]) ++b; bandOf[(size_t) k] = b; }
        subLen = std::max (4, (int) std::lround (0.2 * fs / H));
        relK = 1.f - std::exp (-(float) H / (0.12f * (float) fs));
        upSlow = std::pow (10.f, 1.5f * (float) H / (float) fs / 10.f);   // +1.5 dB/s como máximo
        hiMax = (int) std::lround (3.0 * fs / H);
        mixS.setTime (0.05, fs); reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) in[c][i] = out[c][i] = dl[c][i] = 0;
        pos = dpos = hop = 0; frames = 0; subCount = ru = 0; mixS.v = 0;
        for (int b = 0; b < NB; ++b) { hiN[b] = 0; smooth[b] = sN[b] = 0; curMin[b] = 1e30f; noise[b] = 0; gB[b] = 1; for (int u = 0; u < U; ++u) ring[u][b] = 1e30f; }
    }
    void set (bool on_, float amountPct) { on = on_; amt = clampf (amountPct / 100.f, 0, 1); }
    float getReductionDb() const { return redDb; }   // reducción media aplicada ahora (≤ 0)

    void process (float* L, float* R, int n)
    {
        const float tgt = on && amt > 0 ? 1.f : 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float mv = mixS.next (tgt);
            for (int c = 0; c < 2; ++c)
            {
                float* Xp = c ? R : L; if (! Xp) continue; const float x = Xp[i];
                in[c][pos] = x;
                const float delayed = dl[c][dpos]; dl[c][dpos] = x;
                const float wet = out[c][pos]; out[c][pos] = 0;
                Xp[i] = mv <= 0 ? delayed : mv >= 1 ? wet : delayed + (wet - delayed) * mv;
            }
            dpos = (dpos + 1) % N; pos = (pos + 1) % N;
            if (++hop >= H) { hop = 0; frame (R != nullptr); }
        }
        if (tgt <= 0) redDb = 0;
    }

private:
    void frame (bool stereo)
    {
        const int chs = stereo ? 2 : 1;
        for (int c = 0; c < chs; ++c) { for (int i = 0; i < N; ++i) X[c][i] = in[c][(pos + i) % N] * win[(size_t) i]; fft.forward (X[c]); }
        ++frames;
        float P[NB] {};
        for (int k = 0; k < B; ++k) { float p = 0; for (int c = 0; c < chs; ++c) p += std::norm (X[c][k]); P[bandOf[(size_t) k]] += p / (float) chs; }
        const float depthDb = 30.f * amt, floorG = std::pow (10.f, -depthDb / 20.f);
        const float openDb = 8.f + 5.f * amt, closeDb = 3.f;              // margen sobre el ruido para abrir del todo / cerrar del todo
        for (int b = 0; b < NB; ++b)
        {
            const float w = (float) (edge[(size_t) b + 1] - edge[(size_t) b]), p = P[b] / w;
            smooth[b] = frames < 3 ? p : 0.7f * smooth[b] + 0.3f * p;
            sN[b] = frames < 3 ? p : 0.9f * sN[b] + 0.1f * p;                    // versión más lenta solo para medir el ruido (mínimos sin caídas sueltas)
            if (frames > N / H && sN[b] > 1e-14f) curMin[b] = std::min (curMin[b], sN[b]);     // el silencio digital no cuenta como ruido
            float mn = curMin[b]; for (int u = 0; u < U; ++u) mn = std::min (mn, ring[u][b]);
            {   // el ruido baja al instante; sube rápido solo si el mínimo nuevo se parece al ruido (≤ +6 dB);
                // si el "mínimo" es mucho más alto (una nota sostenida larga), sube muy lento: la voz nunca se toma por ruido
                const float tg = mn > 1e29f ? 0.f : mn * kBias;
                if (noise[b] <= 0 || tg <= noise[b] * 4.f || ++hiN[b] > hiMax) { noise[b] = tg; hiN[b] = 0; } else noise[b] *= upSlow;   // alto más de ~3 s seguidos (≈4,6 s con la ventana): es ruido nuevo de verdad
            }
            float g = 1;
            if (noise[b] > 0)
            {
                const float m = 10.f * std::log10 ((smooth[b] + 1e-20f) / noise[b]);
                const float t = clampf ((m - closeDb) / (openDb - closeDb), 0, 1), e = t * t * (3 - 2 * t);
                g = floorG + (1 - floorG) * e;
            }
            gB[b] = g > gB[b] ? g : gB[b] + (g - gB[b]) * relK;                     // abre al instante, cierra suave
        }
        if (++subCount >= subLen) { subCount = 0; for (int b = 0; b < NB; ++b) { ring[ru][b] = curMin[b]; curMin[b] = 1e30f; } ru = (ru + 1) % U; }
        float gs[NB];
        for (int b = 0; b < NB; ++b) { const float l = gB[std::max (0, b - 1)], r = gB[std::min (NB - 1, b + 1)]; gs[b] = std::max (gB[b], 0.25f * l + 0.5f * gB[b] + 0.25f * r); }
        { float a = 0; for (int b = 2; b < NB; ++b) a += 20.f * std::log10 (gs[b] + 1e-9f); redDb = a / (float) (NB - 2); }
        for (int c = 0; c < chs; ++c)
        {
            for (int k = 0; k < B; ++k) { X[c][k] *= gs[bandOf[(size_t) k]]; if (k > 0 && k < N / 2) X[c][N - k] = std::conj (X[c][k]); }
            fft.inverse (X[c]);
            for (int i = 0; i < N; ++i) out[c][(pos + i) % N] += X[c][i].real() * win[(size_t) i] * 0.5f;
        }
    }

    double fs = 48000; FFT fft; std::vector<float> win; std::complex<float> X[2][N];
    std::array<int, NB + 1> edge {}; std::array<int, B> bandOf {};
    float smooth[NB] {}, sN[NB] {}, curMin[NB] {}, noise[NB] {}, gB[NB] {}, ring[U][NB] {};
    float in[2][N] {}, out[2][N] {}, dl[2][N] {};
    int hiN[NB] {}, hiMax = 560; int pos = 0, dpos = 0, hop = 0, subLen = 37, subCount = 0, ru = 0; long frames = 0;
    bool on = true; float amt = 0.5f, relK = 0.1f, upSlow = 1.f, redDb = 0; Smooth mixS;
};

} // namespace dn
