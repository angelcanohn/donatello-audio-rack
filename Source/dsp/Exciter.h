// HARMONICS — saturador de consola/cinta en paralelo (estilo Abbey Road Saturator):
// DRIVE empuja la señal contra la curva de saturación (sobremuestreo ×2); AMOUNT mezcla seco/saturado como la perilla MIX.
// TUBE = curva asimétrica (armónicos pares, carácter TG/válvula) · BASS / AIR = pre-énfasis antes de saturar y de-énfasis después
#pragma once
#include "Common.h"

namespace dn {

class Exciter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; for (auto* s : { &mixS, &drvS, &tS, &bS, &rS }) s->setTime (0.03, fs);
        const double f2 = fs * 2;
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < 2; ++k) { up[c][k].c = makeBiquad (BqType::LowPass, std::min (20000.0, fs * 0.45), f2, k ? 1.3066 : 0.5412, 0); dn_[c][k].c = up[c][k].c; }
        }
        lastB = lastR = -1; reset();
    }
    void reset() { for (auto& c : up) for (auto& b : c) b.reset(); for (auto& c : dn_) for (auto& b : c) b.reset(); for (auto& c : pre) for (auto& b : c) b.reset(); for (auto& c : post) for (auto& b : c) b.reset(); dc[0] = dc[1] = 0; peak = 0; }
    // amount = MIX (0–100 %) · drive en dB (0–24)
    void set (bool on_, float mixPct, float driveDb, bool tube_, bool bass_, bool air_) { on = on_; mix = clampf (mixPct / 100.f, 0, 1); drive = driveDb; tube = tube_; bass = bass_; air = air_; }
    float getDriveLevel() const { return peak; }          // nivel que llega a la curva (para la interfaz)

    // curva de saturación: pendiente 1 en el origen; TUBE la vuelve asimétrica
    static float curve (float x, float asym)
    {
        const float b = 0.35f * asym; const float y = std::tanh (x + b) - std::tanh (b);
        return y / (1 - std::tanh (b) * std::tanh (b) + 1e-9f);
    }

    void process (float* L, float* R, int n)
    {
        const float mT = on ? mix : 0.f;
        if (mT <= 0 && mixS.v < 1e-5f) { mixS.v = 0; return; }        // 0 %: intacta
        const float bT = bass ? 1.f : 0.f, rT = air ? 1.f : 0.f;
        updateEq (bS.v, rS.v);
        float pk = 0;
        for (int i = 0; i < n; ++i)
        {
            const float m = mixS.next (mT), g = (float) dbToGain (drvS.next (drive)), asym = tS.next (tube ? 1.f : 0.f);
            const float bb = bS.next (bT), rr = rS.next (rT); if ((i & 31) == 0) updateEq (bb, rr);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; const float x = X[i];
                float e = pre[c][1].process (pre[c][0].process (x)) * g;
                pk = std::max (pk, std::fabs (e));
                // sobremuestreo ×2 (relleno con ceros + paso bajo) para que la saturación no genere aliasing
                float o = 0;
                for (int k = 0; k < 2; ++k)
                {
                    float u = up[c][1].process (up[c][0].process (k == 0 ? e * 2 : 0.f));
                    u = curve (u, asym);
                    const float d = dn_[c][1].process (dn_[c][0].process (u)); if (k == 1) o = d;
                }
                o /= g;                                               // ganancia unidad para señales suaves: el DRIVE satura y comprime los picos
                o = post[c][1].process (post[c][0].process (o));
                dc[c] += (o - dc[c]) * 0.0005f; o -= dc[c];
                X[i] = x + (o - x) * m;
            }
        }
        peak = std::max (pk, peak * 0.8f);
    }
private:
    void updateEq (float b, float r)
    {
        if (std::fabs (b - lastB) < 0.01f && std::fabs (r - lastR) < 0.01f) return;
        lastB = b; lastR = r;
        const auto pb = makeBiquad (BqType::LowShelf, 120, fs, 0.7071, 7 * b), pr = makeBiquad (BqType::HighShelf, 5000, fs, 0.7071, 7 * r);
        const auto qb = makeBiquad (BqType::LowShelf, 120, fs, 0.7071, -7 * b * 0.75), qr = makeBiquad (BqType::HighShelf, 5000, fs, 0.7071, -7 * r * 0.7);
        for (int c = 0; c < 2; ++c) { pre[c][0].c = pb; pre[c][1].c = pr; post[c][0].c = qb; post[c][1].c = qr; }
    }
    double fs = 48000; bool on = true, tube = true, bass = false, air = false; float mix = 0.5f, drive = 8, lastB = -1, lastR = -1, dc[2] {}, peak = 0;
    Smooth mixS, drvS, tS, bS, rS; std::array<std::array<Biquad, 2>, 2> up, dn_, pre, post;
};

} // namespace dn
