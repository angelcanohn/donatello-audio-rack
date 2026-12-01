// HARMONIC EXCITER — armónicos generados en paralelo: TUBE (cuerpo en medios), BASS (graves psicoacústicos), AIR (brillo por encima de 8 kHz)
#pragma once
#include "Common.h"

namespace dn {

class Exciter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; for (auto* s : { &aS, &tS, &bS, &rS }) s->setTime (0.03, fs);
        for (int c = 0; c < 2; ++c)
        {
            tubeBp[c][0].c = makeBiquad (BqType::HighPass, 250, fs, 0.7071, 0); tubeBp[c][1].c = makeBiquad (BqType::LowPass, 5000, fs, 0.7071, 0);
            tubeOut[c].c = makeBiquad (BqType::HighPass, 500, fs, 0.7071, 0);
            bassIn[c][0].c = makeBiquad (BqType::LowPass, 120, fs, 0.7071, 0); bassIn[c][1].c = makeBiquad (BqType::LowPass, 120, fs, 0.7071, 0);
            bassOut[c][0].c = makeBiquad (BqType::HighPass, 140, fs, 0.7071, 0); bassOut[c][1].c = makeBiquad (BqType::LowPass, 600, fs, 0.7071, 0);
            airIn[c][0].c = makeBiquad (BqType::HighPass, 5000, fs, 0.7071, 0); airIn[c][1].c = makeBiquad (BqType::HighPass, 5000, fs, 0.7071, 0);
            airOut[c][0].c = makeBiquad (BqType::HighPass, 8000, fs, 0.7071, 0); airOut[c][1].c = makeBiquad (BqType::LowPass, std::min (fs * 0.45, 20000.0), fs, 0.7071, 0);
        }
        envK = onePoleCoef (0.01, fs); reset();
    }
    void reset()
    {
        for (auto* arr : { &tubeBp, &bassIn, &bassOut, &airIn, &airOut }) for (auto& c : *arr) for (auto& b : c) b.reset();
        for (auto& b : tubeOut) b.reset();
        env[0] = env[1] = 0;
    }
    void set (bool on_, float amountPct, bool tube_, bool bass_, bool air_) { on = on_; amt = clampf (amountPct / 100.f, 0, 1); tube = tube_; bass = bass_; air = air_; }

    void process (float* L, float* R, int n)
    {
        const float a = on ? amt : 0.f, tT = tube ? 1.f : 0.f, bT = bass ? 1.f : 0.f, rT = air ? 1.f : 0.f;
        if (a <= 0 && aS.v < 1e-5f) { aS.v = 0; return; }       // 0 %: intacta
        for (int i = 0; i < n; ++i)
        {
            const float av = aS.next (a), tv = tS.next (tT), bv = bS.next (bT), rv = rS.next (rT);
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                float* X = c ? R : L; const float x = X[i]; float add = 0;
                // TUBE: banda media saturada (pares + impares suaves), solo se suman los armónicos
                { const float m = tubeBp[c][1].process (tubeBp[c][0].process (x)); const float d = 2.5f; const float y = std::tanh (m * d) / d + 0.15f * m * m; add += tubeOut[c].process (y - m) * 1.4f * tv; }
                // BASS: rectificación + saturación de los graves → armónicos 2.º–4.º que se oyen en altavoces pequeños
                { const float lo = bassIn[c][1].process (bassIn[c][0].process (x)); const float y = std::fabs (lo) * 0.9f + std::tanh (lo * 3) * 0.35f; add += bassOut[c][1].process (bassOut[c][0].process (y)) * 0.9f * bv; }
                // AIR: agudos excitados (armónicos por encima de 8 kHz) siguiendo la envolvente
                { const float hi = airIn[c][1].process (airIn[c][0].process (x)); env[c] += (std::fabs (hi) - env[c]) * envK; const float y = hi * std::fabs (hi) / (env[c] + 1e-4f); add += airOut[c][1].process (airOut[c][0].process (y)) * 0.55f * rv; }
                X[i] = x + add * av * 0.7f;
            }
        }
    }
private:
    double fs = 48000; bool on = true, tube = true, bass = false, air = true; float amt = 0.3f, envK = 0, env[2] {};
    Smooth aS, tS, bS, rS;
    std::array<std::array<Biquad, 2>, 2> tubeBp, bassIn, bassOut, airIn, airOut; std::array<Biquad, 2> tubeOut;
};

} // namespace dn
