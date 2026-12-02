// HARMONICS — excitador armónico de carácter brillante y sedoso (procesado tipo «compander» con énfasis).
//
//  Por cada canal, a 4× la frecuencia de muestreo:
//   1. Pre-énfasis: una campana ancha (+10 dB) en FOCUS hace que esa región empuje más la saturación.
//   2. Compander: compresión 2:1 (RMS, 3 ms / 120 ms) → saturación asimétrica suave de TODA la señal
//      (sobre todo 2.º armónico, algo de 3.º, como un paso de transistor y transformador) → expansión inversa.
//   3. Des-énfasis: la campana exactamente inversa. La parte lineal queda plana (FOCUS no ecualiza),
//      y los productos de saturación que caerían sobre la zona enfatizada se suavizan: brillo sin aspereza.
//   4. Solo se suma lo que añade la saturación, limitado en banda según la frecuencia de muestreo, y se vuelve
//      a la frecuencia original con un FIR de fase lineal (sin aliasing).
//  Salida = voz original (retrasada lo mismo que el sobremuestreo) + MIX · armónicos, con compensación de volumen.
//  MIX 0 % → la señal original exacta (retrasada 48 muestras, latencia que se informa al DAW).
#pragma once
#include "Common.h"

namespace dn {

// sobremuestreo ×4 con FIR polifásico de fase lineal (193 coeficientes, Kaiser β=10). Latencia total: 48 muestras.
class Oversampler4
{
public:
    static constexpr int N = 193, F = 4, kLatency = (N - 1) / F;
    Oversampler4()
    {
        auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double fc = 0.112, beta = 10.0, M = (N - 1) / 2.0; double sum = 0;
        for (int n = 0; n < N; ++n) { const double m = n - M, r = m / M, sinc = m == 0 ? 2 * fc : std::sin (2 * kPi * fc * m) / (kPi * m); h[n] = sinc * i0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / i0 (beta); sum += h[n]; }
        for (auto& c : h) c /= sum;
        reset();
    }
    void reset() { std::fill (std::begin (xb), std::end (xb), 0.0); std::fill (std::begin (zb), std::end (zb), 0.0); px = pz = 0; }
    // una muestra → cuatro
    inline void up (float x, float* y)
    {
        px = (px + K - 1) % K; xb[px] = x; xb[px + K] = x;
        for (int p = 0; p < F; ++p) { double s = 0; for (int k = 0, j = p; j < N; ++k, j += F) s += h[j] * xb[px + k]; y[p] = (float) (F * s); }
    }
    // cuatro → una (se calcula al recibir la primera sub-muestra: así la latencia total es un número entero de muestras)
    inline float down (const float* y)
    {
        push (y[0]); double s = 0; for (int j = 0; j < N; ++j) s += h[j] * zb[pz + j];
        push (y[1]); push (y[2]); push (y[3]); return (float) s;
    }
private:
    static constexpr int K = (N + F - 1) / F + 1;
    inline void push (double v) { pz = (pz + N - 1) % N; zb[pz] = v; zb[pz + N] = v; }
    double h[N] {}, xb[2 * K] {}, zb[2 * N] {}; int px = 0, pz = 0;
};

class Exciter
{
public:
    static constexpr int latency() { return Oversampler4::kLatency; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; f4 = 4 * fs;
        envA = onePoleCoef (0.003, f4); envR = onePoleCoef (0.120, f4); dcK = (float) (1 - std::exp (-2 * kPi * 12 / f4));
        mixK = onePoleCoef (0.02, fs); lK = onePoleCoef (0.4, fs);
        // límite de los armónicos generados: nunca por encima de ~0,42·fs (ni de 18 kHz)
        const double lim = std::min (18000.0, 0.42 * fs);
        for (auto& c : ch) { c.lp1.c = makeBiquad (BqType::LowPass, lim, f4, 0.54, 0); c.lp2.c = makeBiquad (BqType::LowPass, lim, f4, 1.31, 0); }
        fCur = -1; reset();
    }
    void reset()
    {
        for (auto& c : ch) { c.os.reset(); c.pre.reset(); c.de.reset(); c.lp1.reset(); c.lp2.reset(); c.env = 0; c.dc = 0; }
        dly.assign ((size_t) (2 * (latency() + 1)), 0.f); dp = 0; mCur = mTgt; msD = msO = 1e-9f; comp = 1; lvl = 0;
    }
    // on, MIX 0–100 %, FOCUS 1–12 kHz
    void set (bool o, float mixPct, float focusHz) { on = o; mTgt = o ? clampf (mixPct / 100.f, 0, 1) : 0.f; fTgt = clampf (focusHz, 1000, 12000); }
    float getDriveLevel() const { return lvl; }   // actividad armónica 0–1 (para el piloto de la interfaz)

    // armónicos relativos que añade la saturación (público para pruebas e interfaz)
    static inline float sat (float u) { constexpr float b = 0.45f; const float tb = std::tanh (b), sl = 1 - tb * tb; return (std::tanh (u + b) - tb) / sl; }

    void process (float* L, float* R, int n)
    {
        // FOCUS: deslizamiento logarítmico suave, coeficientes por bloque
        const float fN = fCur < 0 ? fTgt : std::exp (std::log (fCur) + (std::log (fTgt) - std::log (fCur)) * 0.3f);
        if (std::fabs (fN - fCur) > 0.5f) { fCur = fN; fGain = std::pow (fN / 1000.f, 0.3f);   // las regiones altas tienen menos energía: se compensa un poco
            for (auto& c : ch) { c.pre.c = makeBiquad (BqType::Peaking, fN, f4, 0.6, kEmph); c.de.c = makeBiquad (BqType::Peaking, fN, f4, 0.6, -kEmph); } }
        const int DL = (int) dly.size() / 2, D = latency(); float act = 0;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            dly[(size_t) dp] = xl; dly[(size_t) (dp + DL)] = xr; const int rp = (dp - D + DL) % DL; const float dl = dly[(size_t) rp], dr = dly[(size_t) (rp + DL)]; dp = (dp + 1) % DL;
            mCur += (mTgt - mCur) * mixK;
            if (mTgt <= 0 && mCur < 1e-5f) { mCur = 0; comp = 1; L[i] = dl; if (R) R[i] = dr; continue; }   // 0 %: original intacta
            const float hl = harmonics (ch[0], xl), hr = R ? harmonics (ch[1], xr) : hl;
            const float kg = kGain * fGain; float ol = dl + kg * mCur * hl, orr = dr + kg * mCur * hr;
            // compensación de volumen lenta (solo baja): mantiene el nivel de la voz original
            msD += (dl * dl + dr * dr - msD) * lK; msO += (ol * ol + orr * orr - msO) * lK;
            const float tgt = msD > 1e-9f ? clampf (std::sqrt (msD / std::max (msO, 1e-12f)), 0.7f, 1.f) : 1.f; comp += (tgt - comp) * lK * 4;
            L[i] = ol * comp; if (R) R[i] = orr * comp;
            act = std::max (act, std::fabs (kg * mCur * hl));
        }
        lvl = std::max (act * 6.f, lvl * 0.85f); if (lvl > 1) lvl = 1;
    }

private:
    struct Ch { Oversampler4 os; Biquad pre, de, lp1, lp2; float env = 0, dc = 0; };
    static constexpr float kGain = 1.2f, kRef = 0.30f, kDrive = 1.0f, kEmph = 10.f;

    // genera los armónicos de una muestra (trabaja a 4× internamente)
    inline float harmonics (Ch& c, float x)
    {
        float up[4], hs[4]; c.os.up (x, up);
        for (int k = 0; k < 4; ++k)
        {
            const float x4 = up[k], p = c.pre.process (x4);                         // pre-énfasis en FOCUS
            c.env += (x4 * x4 - c.env) * (x4 * x4 > c.env ? envA : envR);           // el compander mide la voz sin énfasis: FOCUS empuja +10 dB más
            const float g = clampf (std::sqrt (kRef / (std::sqrt (c.env) + 1e-7f)), 0.1f, 30.f) * kDrive;   // compresión 2:1 + empuje
            const float u = p * g;
            float r = (sat (u) - u) / g;                                            // solo lo añadido, expandido de vuelta
            r = c.de.process (r);                                                   // des-énfasis (inverso exacto)
            c.dc += (r - c.dc) * dcK; r -= c.dc;
            hs[k] = c.lp2.process (c.lp1.process (r));
        }
        return c.os.down (hs);
    }

    double fs = 48000, f4 = 192000; bool on = true;
    Ch ch[2]; std::vector<float> dly; int dp = 0;
    float envA = 0, envR = 0, dcK = 0, mixK = 0.001f, lK = 0.0001f;
    float fGain = 1, mTgt = 0, mCur = 0, fTgt = 3000, fCur = -1, msD = 1e-9f, msO = 1e-9f, comp = 1, lvl = 0;
};

} // namespace dn
