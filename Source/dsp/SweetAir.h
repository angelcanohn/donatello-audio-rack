// SWEET AIR — voz abierta y detallada sin saturación ni armónicos añadidos.
// Realce dinámico paralelo (la idea del procesado tipo A): dos bandas altas pasan por compresores muy suaves de umbral bajo
// y se suman a la señal. Los detalles bajos (respiración, consonantes, brillo) suben; lo fuerte (las «s», los picos) casi no cambia.
//  · PRESENCE: banda de 3,2 kHz (claridad) · AIR: por encima de 9 kHz (brillo sedoso) · MIX: cantidad de la mezcla paralela.
// Todo es lineal salvo la ganancia lenta de los compresores: no genera armónicos (comprobado en las pruebas: un seno sale limpio).
#pragma once
#include "Common.h"

namespace dn {

class SweetAir
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            bp[c].c = makeBiquad (BqType::BandPass, 3200, fs, 0.8, 0);
            hp[c].c = makeBiquad (BqType::HighPass, 9000, fs, 0.6, 0);
            lp[c].c = makeBiquad (BqType::LowPass, std::min (18000.0, fs * 0.45), fs, 0.7071, 0);
        }
        envA = onePoleCoef (0.0008, fs); relP = onePoleCoef (0.06, fs); relA = onePoleCoef (0.04, fs);
        gAtk = onePoleCoef (0.002, fs); gRel = onePoleCoef (0.05, fs); sm = onePoleCoef (0.03, fs);
        reset();
    }
    void reset() { for (auto& b : bp) b.reset(); for (auto& b : hp) b.reset(); for (auto& b : lp) b.reset(); eP = eA = 0; gP = gA = 1; kP = kA = 0; }
    void set (bool on, float airPct, float presPct, float mixPct)
    {
        const float m = on ? clampf (mixPct / 100.f, 0, 1) : 0.f;
        tA = clampf (airPct / 100.f, 0, 1) * 1.8f * m;    // AIR al 100 %: hasta ~+9 dB en los detalles suaves de arriba
        tP = clampf (presPct / 100.f, 0, 1) * 1.2f * m;   // PRESENCE al 100 %: hasta ~+7 dB en los detalles suaves de 3 kHz
    }
    float getAirBoostDb() const { return boostA; }       // cuánto está levantando cada banda ahora (para la tarjeta)
    float getPresenceBoostDb() const { return boostP; }

    void process (float* L, float* R, int n)
    {
        boostA = boostP = 0;
        if (tA <= 0 && tP <= 0 && kA < 1e-5f && kP < 1e-5f) { kA = kP = 0; return; }   // apagado: señal intacta
        const float thP = 0.0079f, thA = 0.004f, slope = 1.f / 6.f - 1.f;           // umbrales −42 / −48 dBFS · ratio 6:1
        float mbA = 0, mbP = 0;
        for (int i = 0; i < n; ++i)
        {
            kA += (tA - kA) * sm; kP += (tP - kP) * sm;
            const float xl = L[i], xr = R ? R[i] : xl;
            const float pl = bp[0].process (xl), pr = bp[1].process (xr);
            const float al = lp[0].process (hp[0].process (xl)), ar = lp[1].process (hp[1].process (xr));
            const float dp = std::max (std::fabs (pl), std::fabs (pr)), da = std::max (std::fabs (al), std::fabs (ar));
            eP += (dp - eP) * (dp > eP ? envA : relP); eA += (da - eA) * (da > eA ? envA : relA);
            const float tgP = eP > thP ? std::pow (eP / thP, slope) : 1.f, tgA = eA > thA ? std::pow (eA / thA, slope) : 1.f;
            gP += (tgP - gP) * (tgP < gP ? gAtk : gRel); gA += (tgA - gA) * (tgA < gA ? gAtk : gRel);
            const float wp = kP * gP, wa = kA * gA;
            L[i] = xl + wp * pl + wa * al; if (R) R[i] = xr + wp * pr + wa * ar;
            mbP = std::max (mbP, wp); mbA = std::max (mbA, wa);
        }
        boostP = (float) gainToDb (1 + mbP); boostA = (float) gainToDb (1 + mbA);
    }

private:
    double fs = 48000; Biquad bp[2], hp[2], lp[2];
    float envA = 0.02f, relP = 0.0003f, relA = 0.0005f, gAtk = 0.01f, gRel = 0.0004f, sm = 0.0007f;
    float eP = 0, eA = 0, gP = 1, gA = 1, kP = 0, kA = 0, tP = 0, tA = 0, boostA = 0, boostP = 0;
};

} // namespace dn
