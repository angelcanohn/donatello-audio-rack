// HARMONICS — saturación armónica en línea, de una sola perilla (INTENSITY) + OUTPUT.
//
//  Se trabaja a 4× la frecuencia de muestreo (FIR polifásico de fase lineal, sin aliasing):
//   1. FREQ (3k · 5k · 10k) elige la región que más empuja la saturación: antes de saturar esa región sube
//      +10 dB (campana ancha) y los graves (<120 Hz) bajan 4 dB; después se aplican los filtros inversos exactos.
//      El tono de la voz queda igual, pero los armónicos nacen sobre todo de la región elegida
//      (3k presencia · 5k claridad · 10k aire) y los graves no «embarran».
//   2. INTENSITY (0–10) empuja la señal de 0 a +18 dB contra dos etapas suaves:
//        · etapa de válvula: curva asimétrica polarizada → 2.º armónico dominante, cálido;
//        · etapa de transformador: curva simétrica muy suave → algo de 3.º, densidad.
//      La polarización crece un poco con la intensidad (más «color» al apretar).
//   3. La salida se divide por el mismo empuje: con señal baja el nivel no cambia; con señal fuerte la
//      saturación comprime de forma natural (como el hardware al apretarlo).
//   4. Un suavizado de agudos de transformador por encima de ~16 kHz evita el brillo áspero.
//  INTENSITY 0 → la señal original exacta (retrasada 48 muestras, latencia que se informa al DAW).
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
        reset();
    }
    void reset() { std::fill (std::begin (xb), std::end (xb), 0.0); std::fill (std::begin (zb), std::end (zb), 0.0); px = pz = 0; }
    inline void up (float x, float* y)
    {
        px = (px + K - 1) % K; xb[px] = x; xb[px + K] = x;
        for (int p = 0; p < F; ++p) { double s = 0; for (int k = 0, j = p; j < N; ++k, j += F) s += h[j] * xb[px + k]; y[p] = (float) (F * s); }
    }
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
        fs = sampleRate; f4 = 4 * fs; sm = onePoleCoef (0.03, fs);
        dcK = (float) (1 - std::exp (-2 * kPi * 8 / f4));
        for (auto& c : ch)
        {
            c.lsDown.c = makeBiquad (BqType::LowShelf, 120, f4, 0.6, -4); c.lsUp.c = makeBiquad (BqType::LowShelf, 120, f4, 0.6, 4);
            c.hf.c = makeBiquad (BqType::HighShelf, 16000, f4, 0.6, -1.5);
        }
        { const int k = fSel < 0 ? 0 : fSel; fSel = -1; setFreq (k); }
        reset();
    }
    void reset()
    {
        for (auto& c : ch) { c.os.reset(); c.lsDown.reset(); c.lsUp.reset(); c.hsDown.reset(); c.hsUp.reset(); c.xDown.reset(); c.xUp.reset(); c.hf.reset(); c.dc = 0; }
        dly.assign ((size_t) (2 * (latency() + 1)), 0.f); dp = 0; iCur = iTgt; oCur = oTgt; wCur = iTgt > 0 ? 1.f : 0.f; satDb = 0; inPk = 0;
    }
    // INTENSITY 0–10, OUTPUT −12…+12 dB
    void set (bool o, float intensity, float outputDb, int freq = 0) { setFreq (freq); iTgt = o ? clampf (intensity, 0, 10) : 0.f; oTgt = o ? std::pow (10.f, clampf (outputDb, -12, 12) / 20) : 1.f; }
    static constexpr float kFreqs[3] = { 3000.f, 5000.f, 10000.f };
    void setFreq (int k)
    {
        k = k < 0 ? 0 : k > 2 ? 2 : k; if (k == fSel) return; fSel = k;
        const double f = std::min ((double) kFreqs[k], 0.42 * fs);
        const double fx = std::min (k == 2 ? 15000.0 : 9000.0, 0.33 * fs);   // por encima de la región, los agudos extremos empujan menos (sin aliasing)
        for (auto& c : ch) { c.hsDown.c = makeBiquad (BqType::Peaking, f, f4, 0.7, kEmph); c.hsUp.c = makeBiquad (BqType::Peaking, f, f4, 0.7, -kEmph);
                             c.xDown.c = makeBiquad (BqType::HighShelf, fx, f4, 0.6, -6); c.xUp.c = makeBiquad (BqType::HighShelf, fx, f4, 0.6, 6); }
    }
    float getDriveLevel() const { return satDb; }     // dB de «aplastamiento» de la saturación (para el medidor)
    float getInputPeak() const { return inPk; }        // pico de entrada (piloto de señal)

    // curvas públicas (pruebas / interfaz)
    static inline float tube (float x, float b) { const float tb = std::tanh (b), sl = 1 - tb * tb; return (std::tanh (x + b) - tb) / sl; }
    static inline float xfmr (float x) { return std::tanh (x * 0.5f) / 0.5f; }

    void process (float* L, float* R, int n)
    {
        const int DL = (int) dly.size() / 2, D = latency(); float eIn = 0, eOut = 0, pk = 0;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            dly[(size_t) dp] = xl; dly[(size_t) (dp + DL)] = xr; const int rp = (dp - D + DL) % DL; const float dl = dly[(size_t) rp], dr = dly[(size_t) (rp + DL)]; dp = (dp + 1) % DL;
            iCur += (iTgt - iCur) * sm; oCur += (oTgt - oCur) * sm;
            const float wT = iTgt > 0.001f ? 1.f : 0.f; wCur += (wT - wCur) * sm;          // INTENSITY 0 = original exacta (con fundido)
            pk = std::max (pk, std::max (std::fabs (xl), std::fabs (xr)));
            if (wCur < 1e-5f && wT == 0) { wCur = 0; L[i] = dl * oCur; if (R) R[i] = dr * oCur; continue; }
            const float g = std::pow (10.f, iCur * 1.8f / 20), b = 0.2f + 0.045f * iCur;
            const float yl = stage (ch[0], xl, g, b), yr = R ? stage (ch[1], xr, g, b) : yl;
            eIn += dl * dl + dr * dr; eOut += yl * yl + yr * yr;
            L[i] = (dl + (yl - dl) * wCur) * oCur; if (R) R[i] = (dr + (yr - dr) * wCur) * oCur;
        }
        inPk = pk;
        const float d = eIn > 1e-9f ? std::max (0.f, 10 * std::log10 (eIn / std::max (eOut, 1e-12f))) : 0.f;   // cuánto comprime la saturación
        satDb += (d - satDb) * (d > satDb ? 0.5f : 0.15f);
    }

private:
    struct Ch { Oversampler4 os; Biquad lsDown, lsUp, hsDown, hsUp, xDown, xUp, hf; float dc = 0; };
    inline float stage (Ch& c, float x, float g, float b)
    {
        float up[4], y[4]; c.os.up (x, up);
        for (int k = 0; k < 4; ++k)
        {
            float v = c.xDown.process (c.hsDown.process (c.lsDown.process (up[k]))) * g;   // región FREQ +10 dB, graves −4 dB, + INTENSITY
            v = xfmr (tube (v, b));                                      // válvula → transformador
            v = c.xUp.process (c.hsUp.process (c.lsUp.process (v / g)));                 // nivel de vuelta + estantes inversos exactos
            c.dc += (v - c.dc) * dcK; v -= c.dc;
            y[k] = c.hf.process (v);
        }
        return c.os.down (y);
    }
    double fs = 48000, f4 = 192000;
    Ch ch[2]; std::vector<float> dly; int dp = 0;
    static constexpr double kEmph = 10; int fSel = -1;
    float sm = 0.001f, dcK = 0, iTgt = 0, iCur = 0, oTgt = 1, oCur = 1, wCur = 0, satDb = 0, inPk = 0;
};

} // namespace dn
