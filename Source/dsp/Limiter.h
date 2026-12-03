// LIMITER — limitador de picos «brickwall» con lookahead (64 muestras).
//  · ganancia necesaria por muestra (techo / pico), retenida 64 muestras y suavizada con una media de 64 muestras:
//    la ganancia ya ha bajado del todo cuando llega el pico → ninguna muestra pasa del techo (sin distorsión de ataque)
//  · RELEASE: vuelta suave (exponencial) cuando el pico ha pasado · estéreo enlazado
//  · GAIN empuja la señal contra el techo (más volumen); CEILING es el nivel máximo de salida
//  · AUTO GAIN: compensa el GAIN a la salida (rampa de 40 ms, sin clics) → escuchas cómo limita sin que suba el volumen
#pragma once
#include "Common.h"
#include <array>
#include <vector>

namespace dn {

class Limiter
{
public:
    static constexpr int L = 64;
    static int latency() { return L - 1; }
    void prepare (double sampleRate) { fs = sampleRate; mkK = 1.f - std::exp (-1.f / (0.04f * (float) fs)); reset(); }
    void reset()
    {
        for (auto& d : dl) d.fill (0.f); hold.fill (1.f); box.fill (1.f);
        p = 0; boxSum = L; sm = 1; grOut = 0; mk = mkT;
    }
    void set (bool on_, float gainDb, float ceilingDb, float releaseMs, bool autoGain = false)
    {
        mkT = autoGain ? (float) dbToGain (-gainDb) : 1.f;
        on = on_; gIn = (float) dbToGain (gainDb); ceil = (float) dbToGain (clampf (ceilingDb, -30, 0));
        relK = 1.f - std::exp (-1.f / (clampf (releaseMs, 1, 3000) * 0.001f * (float) fs));
    }
    float getGRDb() const { return grOut; }   // reducción actual (≥ 0 dB)

    void process (float* Lc, float* Rc, int n)
    {
        float worst = 1;
        for (int i = 0; i < n; ++i)
        {
            const float xl = Lc[i] * (on ? gIn : 1.f), xr = Rc ? Rc[i] * (on ? gIn : 1.f) : xl;
            const float pk = std::max (std::abs (xl), std::abs (xr));
            const float need = on && pk > ceil ? ceil / pk : 1.f;
            // mínimo de las últimas L muestras (ventana deslizante exacta)
            hold[(size_t) p] = need; float m = 1; for (int k = 0; k < L; ++k) m = std::min (m, hold[(size_t) k]);
            // ataque inmediato, release exponencial
            sm = m < sm ? m : sm + (m - sm) * relK; if (sm > m) sm = m;
            // media de L muestras: rampa de ataque que termina justo en el pico
            boxSum += (double) sm - box[(size_t) p]; box[(size_t) p] = sm; const float g = (float) (boxSum / L);
            dl[0][(size_t) p] = xl; dl[1][(size_t) p] = xr;
            const int r = (p + 1) % L;                     // escrita hace L−1 muestras: alineada con el final de la rampa
            const float gg = on ? g : 1.f, yl = dl[0][(size_t) r] * gg, yr = dl[1][(size_t) r] * gg;
            p = r;
            mk += ((on ? mkT : 1.f) - mk) * mkK;
            Lc[i] = on ? clampf (yl, -ceil, ceil) * mk : yl * mk; if (Rc) Rc[i] = on ? clampf (yr, -ceil, ceil) * mk : yr * mk;
            worst = std::min (worst, g);
        }
        grOut = on ? (float) -gainToDb (worst) : 0.f;
    }

private:
    double fs = 48000; std::array<std::array<float, L>, 2> dl {}; std::array<float, L> hold {}, box {};
    int p = 0; double boxSum = L; float sm = 1, grOut = 0, gIn = 1, mk = 1, mkT = 1, mkK = 0.0005f, ceil = 0.89f, relK = 0.001f; bool on = true;
};

} // namespace dn
