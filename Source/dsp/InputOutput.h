// INPUT (ganancia + low cut + high cut) y OUTPUT (ganancia + medidores)
#pragma once
#include "Common.h"

namespace dn {

class InputStage
{
public:
    // pendientes de LOW CUT / HIGH CUT: 0 = 6 dB/oct (suave, curva de campana ancha) · 1 = 12 dB/oct · 2 = 24 dB/oct (Butterworth)
    static constexpr int kSlopeDb[3] = { 6, 12, 24 };
    static BiquadCoefs firstOrder (bool high, double f, double fs)
    {
        const double k = std::tan (kPi * f / fs); BiquadCoefs c; c.a1 = (k - 1) / (k + 1); c.a2 = 0; c.b2 = 0;
        if (high) { c.b0 = 1 / (1 + k); c.b1 = -c.b0; } else { c.b0 = k / (1 + k); c.b1 = c.b0; }
        return c;
    }
    // coeficientes de una sección de corte (también los usa la interfaz para dibujar la curva)
    static std::array<BiquadCoefs, 2> cut (bool high, double f, int slope, double fs, int& count)
    {
        const auto t = high ? BqType::HighPass : BqType::LowPass;
        if (slope <= 0) { count = 1; return { firstOrder (high, f, fs), BiquadCoefs() }; }
        if (slope == 1) { count = 1; return { makeBiquad (t, f, fs, 0.7071, 0), BiquadCoefs() }; }
        count = 2; return { makeBiquad (t, f, fs, 0.5412, 0), makeBiquad (t, f, fs, 1.3066, 0) };
    }
    void prepare (double sampleRate) { fs = sampleRate; g.setTime (0.03, fs); g.v = 1; lcMix.setTime (0.02, fs); hcMix.setTime (0.02, fs); lcF = hcF = -1; reset(); }
    void reset() { for (auto& c : lc) for (auto& b : c) b.reset(); for (auto& c : hc) for (auto& b : c) b.reset(); }
    void set (float gainDb, bool lcOn_, float lcHz, bool hcOn_, float hcHz, int lcSlope = 2, int hcSlope = 2)
    { gT = (float) dbToGain (gainDb); lcOn = lcOn_; hcOn = hcOn_; lcHzT = lcHz; hcHzT = hcHz; lcST = juce_clamp (lcSlope); hcST = juce_clamp (hcSlope); }
    void process (float* L, float* R, int n)
    {
        if (lcHzT != lcF || lcST != lcS) { lcF = lcHzT; lcS = lcST; const auto c = cut (true, lcF, lcS, fs, lcN); for (auto& ch : lc) { ch[0].c = c[0]; ch[1].c = c[1]; } }
        if (hcHzT != hcF || hcST != hcS) { hcF = std::min (hcHzT, (float) (fs * 0.45)); hcS = hcST; const auto c = cut (false, hcF, hcS, fs, hcN); for (auto& ch : hc) { ch[0].c = c[0]; ch[1].c = c[1]; } }
        const float lT = lcOn ? 1.f : 0.f, hT = hcOn ? 1.f : 0.f;
        const bool idle = std::fabs (g.v - gT) < 1e-6f && std::fabs (gT - 1) < 1e-6f && lcMix.v == 0 && lT == 0 && hcMix.v == 0 && hT == 0;
        if (idle) return;
        for (int i = 0; i < n; ++i)
        {
            const float gg = g.next (gT), lm = lcMix.next (lT), hm = hcMix.next (hT);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; float x = X[i] * gg;
                if (lm > 1e-5f) { float y = lc[c][0].process (x); if (lcN > 1) y = lc[c][1].process (y); x += (y - x) * lm; }
                if (hm > 1e-5f) { float y = hc[c][0].process (x); if (hcN > 1) y = hc[c][1].process (y); x += (y - x) * hm; }
                X[i] = x;
            }
        }
        if (lcMix.v < 1e-5f) lcMix.v = 0; if (hcMix.v < 1e-5f) hcMix.v = 0;
    }
private:
    static int juce_clamp (int s) { return s < 0 ? 0 : s > 2 ? 2 : s; }
    double fs = 48000; Smooth g, lcMix, hcMix; float gT = 1, lcHzT = 80, hcHzT = 20000, lcF = -1, hcF = -1; bool lcOn = false, hcOn = false;
    int lcST = 2, hcST = 2, lcS = -1, hcS = -1, lcN = 2, hcN = 2;
    std::array<std::array<Biquad, 2>, 2> lc, hc;
};

// OUTPUT: CLIPPER (opcional, umbral = CEILING) → GAIN → medidores. El GAIN no empuja el clipper: es el nivel final.
//  SOFT: rodilla suave (lineal hasta la mitad del techo, curva tanh hasta el techo) · HARD: recorte duro · LIMIT: limitador
//  sin latencia (ataque instantáneo, release 80 ms) + recorte de seguridad. Los recortes usan ADAA (antiderivada) contra el aliasing.
class OutputStage
{
public:
    void prepare (double sampleRate) { fs = sampleRate; g.setTime (0.03, fs); g.v = 1; cS.setTime (0.03, fs); relK = (float) (1.0 - std::exp (-1.0 / (0.08 * fs))); for (auto& w : wS) w.setTime (0.01, fs); reset(); }
    void reset() { for (auto& c : st) c = {}; env = 0; cS.v = cT; }
    void set (float gainDb, bool on_, bool clipOn = false, int mode = 0, float ceilDb = -0.3f)
    { gT = on_ ? (float) dbToGain (gainDb) : 1.f; clip = on_ && clipOn; cMode = std::max (0, std::min (2, mode)); cT = (float) dbToGain (clampf (ceilDb, -60.f, 0.f));
      bool idle = true; for (auto& w : wS) if (w.v > 1e-5f) idle = false; if (idle) cS.v = cT; }   // apagado: el techo salta directo al valor (no hay que suavizar nada)
    void process (float* L, float* R, int n, float& peakL, float& peakR)
    {
        float pl = 0, pr = 0, gr = 0, cl = 0, cr = 0;
        for (int i = 0; i < n; ++i)
        {
            const float gg = g.next (gT); float l = L[i], r = R ? R[i] : 0.f;   // el clipper recibe la señal tal cual; el GAIN va después
            float w[3]; bool any = false; for (int m = 0; m < 3; ++m) { w[m] = wS[m].next (clip && cMode == m ? 1.f : 0.f); if (w[m] < 1e-5f) { w[m] = 0; wS[m].v = 0; } else { if (w[m] > 0.9995f) { w[m] = 1; wS[m].v = 1; } any = true; } }
            if (any)
            {
                const float c = cS.next (cT); float yl = 0, yr = 0, wsum = 0;
                float lg = 1; if (w[2] > 0) { const float a = std::max (std::fabs (l), std::fabs (r)) / (c * 0.98f); env = a > env ? a : env + (a - env) * relK; lg = env > 1.f ? 1.f / env : 1.f; }
                // reducción real (curva estática, sin el retardo del antialiasing): solo cuenta lo que pasa del techo
                const float pk = std::max (std::fabs (l), std::fabs (r));
                for (int m = 0; m < 3; ++m) if (w[m] > 0)
                {
                    const float k = m == 2 ? lg : 1.f;
                    yl += w[m] * c * adaa (st[m * 2], l * k / c, m == 0); if (R) yr += w[m] * c * adaa (st[m * 2 + 1], r * k / c, m == 0); wsum += w[m];
                    const double u = pk * k / c, y = m == 0 ? std::fabs (fSoft (u)) : std::fabs (fHard (u));
                    if (pk > 1e-6f) { const float d = (float) gainToDb (pk / std::max (1e-9, y * c)); if (d > 0.01f) gr = std::max (gr, d * w[m]); }
                }
                l = l * (1.f - wsum) + yl; if (R) r = r * (1.f - wsum) + yr;
                { const float lim = c + (1.f - wsum) * std::max (0.f, pk - c); l = clampf (l, -lim, lim); r = clampf (r, -lim, lim); }   /* al encender, el techo entra con el fundido (sin clic) */   // techo absoluto (corrige el leve sobrepaso del antialiasing)
            }
            else for (auto& s : st) { s.x1 = 0; s.F1 = 0; }
            cl = std::max (cl, std::fabs (l)); cr = std::max (cr, std::fabs (r));   // nivel en el clipper (antes del GAIN)
            l *= gg; r *= gg;
            L[i] = l; pl = std::max (pl, std::fabs (l)); if (R) { R[i] = r; pr = std::max (pr, std::fabs (r)); }
        }
        peakL = pl; peakR = R ? pr : pl; lastGR = gr; clipPkL = cl; clipPkR = R ? cr : cl;
    }
    float getGRDb() const { return lastGR; }
    float clipPkL = 0, clipPkR = 0;   // picos a la entrada del GAIN (lo que ve el clipper): el medidor de OUTPUT
    // curvas (u en unidades del techo): soft y hard, con su antiderivada para ADAA de 1.er orden
    static double fSoft (double u) { const double a = std::fabs (u), t = 0.5; return a <= t ? u : (u > 0 ? 1 : -1) * (t + (1 - t) * std::tanh ((a - t) / (1 - t))); }
    static double FSoft (double u) { const double a = std::fabs (u), t = 0.5; if (a <= t) return 0.5 * u * u; const double z = (a - t) / (1 - t); return 0.5 * t * t + t * (a - t) + (1 - t) * (1 - t) * (z + std::log1p (std::exp (-2 * z)) - std::log (2.0)); }
    static double fHard (double u) { return u > 1 ? 1 : u < -1 ? -1 : u; }
    static double FHard (double u) { const double a = std::fabs (u); return a <= 1 ? 0.5 * u * u : a - 0.5; }
private:
    struct Adaa { double x1 = 0, F1 = 0; };
    // ADAA solo sobre el RESIDUO (curva − identidad): por debajo del techo el residuo es 0 y la señal sale idéntica,
    // sin el filtrado de media muestra que el ADAA aplicaría a toda la señal. Solo la parte recortada se antialiasa.
    static double rSoft (double u) { return fSoft (u) - u; }  static double RSoft (double u) { return FSoft (u) - 0.5 * u * u; }
    static double rHard (double u) { return fHard (u) - u; }  static double RHard (double u) { return FHard (u) - 0.5 * u * u; }
    static float adaa (Adaa& s, float x, bool soft)
    {
        const double F = soft ? RSoft (x) : RHard (x), d = (double) x - s.x1;
        double res;
        if (F == 0.0 && s.F1 == 0.0) res = 0.0;                                                   // ambas muestras bajo el techo
        else res = std::fabs (d) < 1e-5 ? (soft ? rSoft (0.5 * (x + s.x1)) : rHard (0.5 * (x + s.x1))) : (F - s.F1) / d;
        s.x1 = x; s.F1 = F; return (float) (x + res);
    }
    double fs = 48000; Smooth g, cS, wS[3]; float gT = 1, cT = 0.966f, env = 0, relK = 0.0003f, lastGR = 0; bool clip = false; int cMode = 0; Adaa st[6];
};

} // namespace dn
