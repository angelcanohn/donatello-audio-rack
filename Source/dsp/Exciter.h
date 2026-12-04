// HARMONICS — saturación de transistores con compander, modelada sobre una configuración de referencia concreta:
//   saturación de transistores (no válvulas) · compander ratio 2.5 · compander 80 Hz – FOCUS (3k/5k/10k)
//   · blend del compander 100 % · ganancia de saturación 50 (INTENSITY 5) · MIX 50 % · EQ previa y posterior planas.
//
//  Por cada canal, a 4× la frecuencia de muestreo (FIR polifásico de fase lineal, sin aliasing):
//   1. Compander, etapa de compresión: el detector escucha solo la banda 80 Hz – FOCUS y comprime 2.5:1
//      (RMS, 5 ms / 90 ms) antes de saturar. Los medios fuertes se aplanan y saturan menos; lo que está por encima
//      de FOCUS no dispara la compresión y satura con todo su nivel → carácter brillante.
//      (La compresión es una ganancia, sin filtros sobre la señal: no hay giros de fase.)
//   2. Saturación de transistores: curva suave asimétrica (2.º, 3/4) mezclada con una curva algebraica más «dura» (3.º, 1/4),
//      empujada por INTENSITY (0–10 → 0 a +36 dB, curva progresiva; 5 = +24 dB).
//   3. Compander, etapa de expansión: lo que añade la saturación se devuelve con la ganancia inversa (sin filtros
//      sobre la señal procesada: sin giros de fase ni phasing). La parte lineal es la voz original exacta.
//   4. MIX mezcla la voz original con la procesada (50 % por defecto) y OUTPUT da el nivel final.
//  INTENSITY 0 o MIX 0 → la señal original exacta (retrasada 48 muestras, latencia que se informa al DAW).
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
        const double fc = 0.117, beta = 10.0, M = (N - 1) / 2.0; double sum = 0;
        for (int n = 0; n < N; ++n) { const double m = n - M, r = m / M, sinc = m == 0 ? 2 * fc : std::sin (2 * kPi * fc * m) / (kPi * m); h[n] = sinc * i0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / i0 (beta); sum += h[n]; }
        for (auto& c : h) c /= sum;
        for (int p = 0; p < F; ++p) for (int k = 0, j = p; j < N; ++k, j += F) { hp[p][k] = h[j]; np[p] = k + 1; }   // coeficientes por fase, contiguos
        reset();
    }
    void reset() { std::fill (std::begin (xb), std::end (xb), 0.0); std::fill (std::begin (zb), std::end (zb), 0.0); px = pz = 0; }
    inline void up (float x, float* y)
    {
        px = (px + K - 1) % K; xb[px] = x; xb[px + K] = x;
        const double* xv = xb + px;
        for (int p = 0; p < F; ++p) { const double* c = hp[p]; double s = 0; for (int k = 0; k < np[p]; ++k) s += c[k] * xv[k]; y[p] = (float) (F * s); }
    }
    inline float down (const float* y)
    {
        push (y[0]); const double* z = zb + pz; double s0 = 0, s1 = 0, s2 = 0, s3 = 0; int j = 0;
        for (; j + 3 < N; j += 4) { s0 += h[j] * z[j]; s1 += h[j + 1] * z[j + 1]; s2 += h[j + 2] * z[j + 2]; s3 += h[j + 3] * z[j + 3]; }
        for (; j < N; ++j) s0 += h[j] * z[j];
        const double s = (s0 + s1) + (s2 + s3);
        push (y[1]); push (y[2]); push (y[3]); return (float) s;
    }
private:
    static constexpr int K = (N + F - 1) / F + 1;
    inline void push (double v) { pz = (pz + N - 1) % N; zb[pz] = v; zb[pz + N] = v; }
    double h[N] {}, xb[2 * K] {}, zb[2 * N] {}, hp[F][K] {}; int np[F] {}, px = 0, pz = 0;
};

class Exciter
{
public:
    static constexpr int latency() { return Oversampler4::kLatency; }
    static constexpr float kFreqs[3] = { 3000.f, 5000.f, 10000.f };   // FOCUS = corte alto del compander

    void prepare (double sampleRate)
    {
        fs = sampleRate; f4 = 4 * fs; sm = onePoleCoef (0.03, fs); lK = onePoleCoef (0.4, fs);
        envA = onePoleCoef (0.005, f4); envR = onePoleCoef (0.090, f4);
        const double lim = std::min (18000.0, 0.42 * fs);
        for (auto& c : ch) { c.hp.c = makeBiquad (BqType::HighPass, 80, f4, 0.707, 0); c.lp1.c = makeBiquad (BqType::LowPass, lim, f4, 0.54, 0); c.lp2.c = makeBiquad (BqType::LowPass, lim, f4, 1.31, 0);
                             const double fx = std::min (12000.0, 0.3 * fs); c.xd.c = makeBiquad (BqType::HighShelf, fx, f4, 0.6, -6); c.xu.c = makeBiquad (BqType::HighShelf, fx, f4, 0.6, 6); }
        { const int k = fSel < 0 ? 0 : fSel; fSel = -1; setFreq (k); }
        reset();
    }
    void reset()
    {
        for (auto& c : ch) { c.os.reset(); c.hp.reset(); c.lp.reset(); c.xd.reset(); c.xu.reset(); c.lp1.reset(); c.lp2.reset(); c.env = 0; }
        dly.assign ((size_t) (2 * (latency() + 1)), 0.f); dp = 0; iCur = iTgt; oCur = oTgt; mCur = mTgt; satDb = 0; inPk = 0; msD = msO = 1e-9f; comp = 1;
    }
    void setFreq (int k)
    {
        k = k < 0 ? 0 : k > 2 ? 2 : k; if (k == fSel) return; fSel = k;
        for (auto& c : ch) c.lp.c = makeBiquad (BqType::LowPass, std::min ((double) kFreqs[k], 0.45 * fs), f4, 0.707, 0);
    }
    // INTENSITY 0–10 (ganancia de saturación 0–100), OUTPUT −12…+12 dB, FOCUS 0/1/2 (3k/5k/10k), MIX 0–100 %
    void set (bool o, float intensity, float outputDb, int freq = 0, float mixPct = 50)
    {
        setFreq (freq); iTgt = o ? clampf (intensity, 0, 10) : 0.f; oTgt = o ? std::pow (10.f, clampf (outputDb, -12, 12) / 20) : 1.f;
        mTgt = o && iTgt > 0.001f ? clampf (mixPct / 100.f, 0, 1) : 0.f;
    }
    float getDriveLevel() const { return satDb; }
    float getInputPeak() const { return inPk; }

    // saturación de transistores: 3/4 curva asimétrica suave (2.º), 1/4 algebraica (3.º, más dura)
    static inline float tg (float u) { constexpr float b = 0.4f; static const float tb = std::tanh (b), sl = 1 - tb * tb; return 0.75f * (std::tanh (u + b) - tb) / sl + 0.25f * u / std::sqrt (1 + u * u); }

    void process (float* L, float* R, int n)
    {
        const int DL = (int) dly.size() / 2, D = latency(); float pk = 0, eD = 0, eW = 0;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            dly[(size_t) dp] = xl; dly[(size_t) (dp + DL)] = xr; const int rp = (dp - D + DL) % DL; const float dl = dly[(size_t) rp], dr = dly[(size_t) (rp + DL)]; dp = (dp + 1) % DL;
            iCur += (iTgt - iCur) * sm; oCur += (oTgt - oCur) * sm; mCur += (mTgt - mCur) * sm;
            pk = std::max (pk, std::max (std::fabs (xl), std::fabs (xr)));
            if (mTgt <= 0 && mCur < 1e-5f) { mCur = 0; comp = 1; L[i] = dl * oCur; if (R) R[i] = dr * oCur; continue; }   // original exacta
            if (iCur != gFor) { gFor = iCur; gCache = std::pow (10.f, 36.f * std::pow (iCur / 10.f, 0.6f) / 20); }   // INTENSITY 5 (ganancia 50) ≈ +24 dB · solo se recalcula si cambia
            const float g = gCache;
            const float hl = residual (ch[0], xl, g), hr = R ? residual (ch[1], xr, g) : hl;
            const float wl = dl + hl, wr = dr + hr;                                      // señal 100 % procesada
            eD += dl * dl + dr * dr; eW += wl * wl + wr * wr;
            float ol = dl + mCur * hl, orr = dr + mCur * hr;
            msD += (dl * dl + dr * dr - msD) * lK; msO += (ol * ol + orr * orr - msO) * lK;     // compensación de volumen lenta (solo baja)
            const float t = msD > 1e-9f ? clampf (std::sqrt (msD / std::max (msO, 1e-12f)), 0.7f, 1.f) : 1.f; comp += (t - comp) * lK * 4;
            L[i] = ol * comp * oCur; if (R) R[i] = orr * comp * oCur;
        }
        inPk = pk;
        const float d = eD > 1e-9f ? std::max (0.f, 10 * std::log10 (eD / std::max (eW, 1e-12f))) : 0.f;
        satDb += (d - satDb) * (d > satDb ? 0.5f : 0.15f);
    }

private:
    struct Ch { Oversampler4 os; Biquad hp, lp, xd, xu, lp1, lp2; float env = 0; };
    static constexpr float kRatio = 2.5f, kRef = 0.03f;

    // lo que añade la saturación (ya expandido), a la frecuencia original
    inline float residual (Ch& c, float x, float g)
    {
        float up[4], y[4]; c.os.up (x, up);
        for (int k = 0; k < 4; ++k)
        {
            const float v = up[k], b = c.lp.process (c.hp.process (v));                // banda del compander 80 Hz – FOCUS
            c.env += (b * b - c.env) * (b * b > c.env ? envA : envR);
            const float e = std::sqrt (c.env) + 1e-7f, cg = e <= kRef ? 1.f : clampf (std::pow (e / kRef, 1 / kRatio - 1), 0.1f, 1.f);   /* bajo la referencia la potencia es ≥ 1 → 1: se evita el cálculo */   // compresión 2.5:1 (solo baja)
            const float pre = c.xd.process (v * cg);                                     // compresión + agudos extremos −6 dB (sin aliasing)
            const float r = c.xu.process (tg (pre * g) / g - pre) / cg;                  // lo añadido, estante inverso y expansión
            y[k] = c.lp2.process (c.lp1.process (r));
        }
        return c.os.down (y);
    }
    double fs = 48000, f4 = 192000; int fSel = -1;
    Ch ch[2]; std::vector<float> dly; int dp = 0;
    float sm = 0.001f, lK = 0.0001f, envA = 0, envR = 0, iTgt = 0, iCur = 0, oTgt = 1, oCur = 1, mTgt = 0, mCur = 0, satDb = 0, inPk = 0, msD = 1e-9f, msO = 1e-9f, comp = 1, gFor = -1, gCache = 1;
};

} // namespace dn
