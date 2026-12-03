// ANALOG DOUBLER — doblaje artificial al estilo ADT (dos grabadoras de cinta).
//  La voz original va al centro sin tocar. Cada «máquina» es una copia con su propio retardo:
//   · TIMING: separación base (ms). La máquina B va algo más lejos que la A, para que no sean idénticas.
//   · DRIFT: cuánto se desvía la velocidad de cada cinta (variación aleatoria SUAVIZADA, nunca un LFO periódico:
//     así no suena a chorus) + un flutter muy leve.
//   · SPEED: lo rápido que cambian esas desviaciones (wow lento ↔ inestable).
//   · WIDTH: apertura estéreo de las dos copias (0 = centro, 100 = A izquierda / B derecha).
//   · WARMTH: saturación de cinta + pérdida de agudos del cabezal + leve «head bump» (solo en las copias).
//   · MIX: nivel de las copias frente a la voz (con compensación para que el volumen no salte).
//  Sin realimentación: nunca hay repeticiones. Interpolación Hermite de 4 puntos en las líneas de retardo.
#pragma once
#include "Common.h"
#include <vector>
#include <cmath>

namespace dn {

class AnalogDoubler
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; N = (int) std::ceil (0.12 * fs) + 8; buf.assign ((size_t) N * 2, 0.f); w = 0;
        for (int m = 0; m < 2; ++m) { auto& M = mac[m]; M.rnd = Xorshift (m ? 0x9e3779b9u : 0x85ebca6bu); M.cur = M.tgt = M.s1 = M.s2 = 0; M.cnt = 0; M.fl1 = M.fl2 = 0; M.d.v = (float) (baseMs (m) * 0.001 * fs); M.d.setTime (0.12, fs); M.sat = 0; }
        pS.setTime (0.03, fs); mS.setTime (0.03, fs); wS.setTime (0.03, fs); hS.setTime (0.05, fs);
        pS.v = width; mS.v = 0; wS.v = warmth; hS.v = 1;
        setWarmth (warmth, true); reset();
    }
    void reset() { pS.v = width; wS.v = warmth; std::fill (buf.begin(), buf.end(), 0.f); for (auto& M : mac) { M.lp1 = M.lp2 = 0; M.bump.reset(); } }
    void setOn (bool b) { on = b; }
    void setMix (float pct) { mix = clampf (pct / 100.f, 0, 1); }
    void setWidth (float pct) { width = clampf (pct / 100.f, 0, 1); }
    void setTiming (float ms) { timing = clampf (ms, 5, 60); }
    void setDrift (float pct) { drift = clampf (pct / 100.f, 0, 1); }
    void setSpeed (float pct) { speed = clampf (pct / 100.f, 0, 1); }
    void setWarmth (float pct, bool force = false)
    {
        const float t = clampf (pct / 100.f, 0, 1); if (! force && std::abs (t - warmth) < 1e-4f) return; warmth = t;
        const double fc = 17000.0 * std::pow (6500.0 / 17000.0, (double) t);              // pérdida de agudos del cabezal
        lpK = (float) (1.0 - std::exp (-2.0 * kPi * std::min (fc, fs * 0.45) / fs));
        for (auto& M : mac) M.bump.c = makeBiquad (BqType::Peaking, 110, fs, 0.9, 2.5 * t);   // head bump
    }

    void process (float* L, float* R, int n)
    {
        const float wetT = on ? mix : 0.f;
        if (wetT <= 0 && mS.v < 1e-5f) { mS.v = 0; return; }                  // apagado y sin cola: no toca la señal
        const double rate = 0.12 * std::pow (35.0, (double) speed);                   // 0,12 … 4,2 cambios por segundo
        const int period = std::max (16, (int) (fs / rate));
        const float depth = (float) ((0.15 + 2.2 * drift) * 0.001 * fs);                // desviación máx. del retardo (muestras)
        const float fK = 1.f - std::exp (-2.f * (float) kPi * (float) (rate * 1.8) / (float) fs);   // suavizado de la modulación
        const float flK = 1.f - std::exp (-2.f * (float) kPi * 7.f / (float) fs), flD = (float) (0.04 * drift * 0.001 * fs);
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl, x = 0.5f * (xl + xr);
            buf[(size_t) w] = x; buf[(size_t) (w + N)] = x;
            const float m = mS.next (wetT), pw = pS.next (width), wm = wS.next (warmth);
            float out[2];
            for (int k = 0; k < 2; ++k)
            {
                auto& M = mac[k];
                if (--M.cnt <= 0)                                                     // nuevo destino aleatorio, con período irregular
                {
                    M.tgt = (float) (M.rnd.next01() * 2 - 1); M.cnt = (int) (period * (0.6 + 0.8 * M.rnd.next01()));
                }
                M.s1 += (M.tgt - M.s1) * fK; M.s2 += (M.s1 - M.s2) * fK;              // ruido escalonado → curva suave (2 polos)
                const float fn = (float) (M.rnd.next01() * 2 - 1); M.fl1 += (fn - M.fl1) * flK; M.fl2 += (M.fl1 - M.fl2) * flK;
                const float dT = (float) (baseMs (k) * 0.001 * fs);
                float d = M.d.next (dT) + M.s2 * depth + M.fl2 * flD * 6.f;
                d = clampf (d, 2.f, (float) N - 4.f);
                float y = readHermite (d);
                // cinta: saturación suave + pérdida de agudos + head bump
                const float drive = 1.f + 3.f * wm;
                y = std::tanh (y * drive) / drive * (1.f + 0.15f * wm);
                M.lp1 += (y - M.lp1) * lpK; M.lp2 += (M.lp1 - M.lp2) * lpK; y = M.bump.process (M.lp2);
                out[k] = y;
            }
            w = (w + 1) % N;
            // A a la izquierda, B a la derecha (ley de potencia constante); MIX compensado para que el volumen no salte
            const float th = (1.f - pw) * (float) kPi * 0.25f, ca = std::cos (th), sa = std::sin (th);   // 0 → centro
            const float aL = out[0] * ca + out[1] * sa, aR = out[0] * sa + out[1] * ca;
            const float dry = 1.f - 0.28f * m, wet = 0.62f * m;
            if (R) { L[i] = xl * dry + aL * wet; R[i] = xr * dry + aR * wet; }
            else L[i] = xl * dry + 0.5f * (aL + aR) * wet;
        }
    }

private:
    struct Machine { Xorshift rnd { 1 }; float cur = 0, tgt = 0, s1 = 0, s2 = 0, fl1 = 0, fl2 = 0, lp1 = 0, lp2 = 0, sat = 0; int cnt = 0; Smooth d; Biquad bump; };
    double baseMs (int k) const { return k == 0 ? timing : timing * 1.31 + 3.0; }
    inline float readHermite (float d) const
    {
        const float rp = (float) w - d + (float) N; int i1 = (int) rp; const float f = rp - (float) i1;
        i1 %= N; const int i0 = i1 == 0 ? N - 1 : i1 - 1;
        const float y0 = buf[(size_t) i0], y1 = buf[(size_t) i1], y2 = buf[(size_t) i1 + 1], y3 = buf[(size_t) i1 + 2];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    double fs = 48000; int N = 1, w = 0; std::vector<float> buf; Machine mac[2];
    bool on = true; float mix = 0.5f, width = 0.7f, timing = 24, drift = 0.35f, speed = 0.3f, warmth = 0.3f, lpK = 0.5f;
    Smooth pS, mS, wS, hS;
};

} // namespace dn
