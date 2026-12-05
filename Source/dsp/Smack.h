// SMACK!! — realzador de batería (bombo, redoblante o toms): que suene enorme y potente.
//  · PUNCH: realza el golpe (detector de transitorios: envolvente rápida contra lenta) — hasta +12 dB en el ataque
//  · BODY: tono que se dispara con cada golpe (resonador afinado: bombo ~55 Hz, redoblante ~190 Hz; TUNE ±12 semitonos)
//  · CRACK: el ataque brillante solo en el golpe (bombo: el click del mazo 3–5 kHz · redoblante: bordonera/aro 2–7 kHz)
//  · SUSTAIN: alarga (+) o acorta (−) la cola del golpe
//  · SMASH: compresión paralela fuerte (umbral fijo) con un toque de saturación: el «tamaño»
//  · MIX paralelo. Sin latencia. Todo en 0 (o MIX 0 / apagado) = señal intacta.
#pragma once
#include "Common.h"

namespace dn {

class Smack
{
public:
    static inline float SMK = 0.8f;
    void prepare (double sampleRate)
    {
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        fA = k (0.0005); fR = k (0.02); sA = k (0.015); sR = k (0.15); tR = k (0.06);
        cA = k (0.001); cR = k (0.06); bA = k (0.002); bR = k (0.12);
        for (auto* s : { &pS, &bS, &crS, &suS, &smS, &mxS }) s->setTime (0.03, fs);
        cfg = -1; reset();
    }
    void reset() { for (auto& c : ch) c = {}; tEnv = smE = 0; fE = sE = hit = cEnv = bEnv = 0; hitM = 0; }
    // pcts en %, sustain −100…100, tune en semitonos, drum: 0 bombo · 1 redoblante · 2 toms
    void set (bool on_, int drum_, float punch, float body, float crack, float sustain, float smash, float tune, float mix)
    {
        on = on_; drum = std::clamp (drum_, 0, 2); tP = punch / 100.f; tB = body / 100.f; tC = crack / 100.f; tS = sustain / 100.f; tSm = smash / 100.f; tM = mix / 100.f; tn = clampf (tune, -12, 12);
    }
    float getHit() const { return hitM; }   // 0…1: qué tan fuerte fue el último golpe (para la luz)

    void process (float* L, float* R, int n)
    {
        hitM = 0;
        const float on1 = on ? 1.f : 0.f;
        if (! on && mxS.v < 1e-5f) { mxS.v = 0; return; }
        const float key = (float) drum + tn * 0.01f;
        if (key != cfg) configure();
        for (int i = 0; i < n; ++i)
        {
            const float p = pS.next (tP), b = bS.next (tB), cr = crS.next (tC), su = suS.next (tS), sm = smS.next (tSm), mx = mxS.next (tM * on1);
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr), a = std::fabs (det.process (m));
            // ---- detector de golpes
            fE += (a - fE) * (a > fE ? fA : fR); sE += (a - sE) * (a > sE ? sA : sR);
            const float tr = fE > 1e-5f ? clampf (20 * std::log10 ((fE + 1e-9f) / (sE + 1e-6f)), 0, 24) : 0.f;   // dB que el golpe sobresale
            const float h = clampf (tr / 12.f, 0, 1); hit = std::max (h, hit - (1 - std::exp (-1.f / (0.08f * (float) fs)))); hitM = std::max (hitM, hit);
            cEnv += (h - cEnv) * (h > cEnv ? cA : cR); bEnv += (h - bEnv) * (h > bEnv ? bA : bR);
            // ganancia de transitorio (PUNCH) y de cola (SUSTAIN): la cola es cuando la rápida cae por debajo de la lenta
            tEnv = std::max (h, tEnv - tEnv * tK);                                           // «recién golpeó»: cae en 50–80 ms
            const float tail = sE > 3e-4f ? clampf (1 - tEnv * 1.5f, 0, 1) : 0.f;           // la cola = lo que viene después del golpe (mientras suena)
            const float gDb = p * 12.f * clampf (tr / 9.f, 0, 1) + su * 9.f * tail;
            const float g = std::pow (10.f, gDb / 20);
            float y[2] = { xl * g, xr * g };
            for (int c = 0; c < (R ? 2 : 1); ++c)
            {
                auto& s = ch[c]; const float x = c ? xr : xl;
                // BODY: resonador afinado, alimentado por la señal y abierto solo con el golpe
                const float bd = s.body.process (x) * bEnv * b * pick (4.8f, 2.2f, 3.6f);
                // CRACK: banda aguda solo en el ataque
                const float ck = s.crack2.process (s.crack1.process (x)) * cEnv * cr * pick (7.0f, 3.0f, 4.5f);
                y[c] += bd + ck;
            }
            // ---- SMASH: compresión paralela fuerte (umbral fijo −26 dBFS, 10:1, ataque 1 ms, suelta 70 ms) + saturación suave
            {
                const float pk = std::max (std::fabs (y[0]), std::fabs (R ? y[1] : y[0]));
                smE = pk > smE ? pk : smE + (pk - smE) * smRk; /* atrapa el golpe al instante (sin picos sueltos) */ const float lv = 20 * std::log10 (smE + 1e-9f), ov = lv + 26;
                const float grd = ov > 0 ? ov * 0.9f : 0.f, gc = std::pow (10.f, (-grd + 16) / 20);   // +14 dB de compensación FIJA
                for (int c = 0; c < (R ? 2 : 1); ++c) { const float q = y[c] * gc; y[c] += std::tanh (q * 0.8f) / 0.8f * sm * SMK; }
            }
            L[i] = xl + (y[0] - xl) * mx; if (R) R[i] = xr + (y[1] - xr) * mx;
        }
    }

private:
    void configure()
    {
        const double st = std::pow (2.0, tn / 12.0);
        const double fb = pick (55.0, 190.0, 100.0) * st, fc1 = pick (2800.0, 2200.0, 1600.0), fc2 = pick (5500.0, 7500.0, 5000.0);   // toms: cuerpo ~100 Hz, ataque del palo 1,6–5 kHz
        for (auto& c : ch) { c.body.c = makeBiquad (BqType::BandPass, fb, fs, pick (5.0, 4.0, 4.5), 0); c.crack1.c = makeBiquad (BqType::HighPass, fc1, fs, 0.7071, 0); c.crack2.c = makeBiquad (BqType::LowPass, fc2, fs, 0.7071, 0); }
        det.c = makeBiquad (BqType::HighPass, pick (30.0, 120.0, 50.0), fs, 0.7071, 0);
        smAk = onePoleCoef (0.001, fs); smRk = onePoleCoef (0.07, fs); tK = onePoleCoef (pick (0.08, 0.05, 0.10), fs);   // toms: el golpe dura más antes de la cola
        cfg = (float) drum + tn * 0.01f;
    }
    struct Ch { Biquad body, crack1, crack2; } ch[2];
    double fs = 48000; Biquad det;
    float fA = 0, fR = 0, sA = 0, sR = 0, tR = 0, cA = 0, cR = 0, bA = 0, bR = 0, smAk = 0, smRk = 0;
    float tEnv = 0, tK = 0.001f, fE = 0, sE = 0, hit = 0, cEnv = 0, bEnv = 0, smE = 0, hitM = 0, cfg = -1, tn = 0;
    float tP = 0.5f, tB = 0.4f, tC = 0.4f, tS = 0, tSm = 0.3f, tM = 1; bool on = true; int drum = 0;
    template <class T> T pick (T kick, T snare, T tom) const { return drum == 1 ? snare : drum == 2 ? tom : kick; }
    Smooth pS, bS, crS, suS, smS, mxS;
};

} // namespace dn
