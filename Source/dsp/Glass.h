// GLASS — compresor transparente: por más que se apriete, no suena comprimido.
//  · Dos etapas que se reparten el trabajo (cada una hace poco):
//      1) NIVELADOR lento (RMS 200 ms, ataque 120 ms, suelta 700 ms): iguala frases fuertes y suaves como quien mueve el fader
//      2) COMPRESOR suave (RMS 15 ms, ataque 10 ms) con liberación dependiente del programa (rápida tras un pico corto, lenta si se sostiene)
//  · Rodilla muy ancha y ratio moderado: nunca «aplasta»
//  · Look-ahead de 3 ms: el ataque llega a tiempo sin deformar la onda (sin distorsión por ganancia rápida)
//  · Congelado en pausas: cuando la voz calla, la ganancia no se recupera → no «respira» (no sube el ruido ni las respiraciones)
//  · Detector sin graves (HP 120 Hz): los golpes de micrófono y los graves no la hacen bombear
//  · Umbral FIJO y GAIN manual: nada automático que mueva el volumen
// SQUEEZE 0 % / apagado = señal retrasada exacta. Latencia: 3 ms (informada al DAW).
#pragma once
#include "Common.h"
#include <vector>

namespace dn {

class Glass
{
public:
    static inline float GAP0 = 0.5f, GAPK = 1.6f; static inline double RZ1 = 0.15, RZ2 = 0.1, M1 = 0.1, A1 = 0.2, R1 = 1.0, M2 = 0.02, A2 = 0.015, R2F = 0.3, R2S = 1.2;
    static int latencyFor (double fs) { return (int) std::lround (0.003 * fs); }
    int latency() const { return lat; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; lat = latencyFor (fs); auto k = [&] (double t) { return onePoleCoef (t, fs); };
        m1K = k (M1); a1K = k (A1); r1K = k (R1);
        m2K = k (M2); a2K = k (A2); r2F = k (R2F); r2S = k (R2S); hK = k (0.4); hD = k (1.5); fK = k (0.02); rLong = k (2.5); rZ1 = k (RZ1); rZ2 = k (RZ2); pauseMax = (int) fs;
        sqS.setTime (0.03, fs); gS.setTime (0.03, fs); mxS.setTime (0.03, fs);
        hp.c = makeBiquad (BqType::HighPass, 120, fs, 0.7071, 0);
        dl[0].assign ((size_t) lat, 0.f); dl[1].assign ((size_t) lat, 0.f); reset();
    }
    void reset() { hp.reset(); pauseN = 0; msF = ms1 = ms2 = 0; gr1 = gr2 = 0; hold = 0; dp = 0; sqS.v = 0; for (auto& d : dl) std::fill (d.begin(), d.end(), 0.f); grM = 0; }
    void set (bool on_, float squeezePct, float gainDb, float mixPct)
    {
        on = on_; sq = clampf (squeezePct / 100.f, 0, 1); gT = (float) dbToGain (clampf (gainDb, -6, 24)); mx = clampf (mixPct / 100.f, 0, 1);
    }
    float getGR() const { return grM; }   // reducción máxima del bloque (dB)

    void process (float* L, float* R, int n)
    {
        grM = 0;
        const float tgt = on ? sq : 0.f;
        if (tgt <= 0 && sqS.v < 1e-5f)
        {   // apagado: solo el retardo del look-ahead (exacto), con la ganancia manual fuera
            for (int i = 0; i < n; ++i) { for (int c = 0; c < 2; ++c) { float* X = c ? R : L; if (! X) continue; auto& d = dl[c]; const float x = X[i]; X[i] = d[(size_t) dp]; d[(size_t) dp] = x; } dp = (dp + 1) % lat; }
            sqS.v = 0; gr1 = gr2 = 0; ms1 = ms2 = 0; return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float s = sqS.next (tgt), gm = gS.next (gT), wm = mxS.next (mx);
            const float xl = L[i], xr = R ? R[i] : xl;
            // detector (sin graves), del lado de la entrada adelantada
            const float d = hp.process (0.5f * (xl + xr)), e = d * d;
            // ---- etapa 1: nivelador
            msF += (e - msF) * fK; const float lf = 10 * std::log10 (msF + 1e-12f);   // detector rápido de pausas (20 ms)
            ms1 += (e - ms1) * m1K; const float l1 = 10 * std::log10 (ms1 + 1e-12f);
            const float th1 = -20 - 18 * s, ra1 = 1.4f + 2.0f * s;
            const float t1 = knee (l1 - th1, 14.f, 1 - 1 / ra1);
            const bool pause1 = lf < std::max (-50.f, th1 - 26);                                       // voz callada: no se recupera (sin respiración)
            pauseN = pause1 ? pauseN + 1 : 0; const bool longPause = pauseN > pauseMax;      // silencio largo (> 1 s): suelta muy despacio, sin que se note
            if (t1 > gr1) gr1 += (t1 - gr1) * std::min (0.5f, a1K * (1 + std::max (0.f, t1 - gr1 - GAP0) * GAPK * 1.5f)); /* un salto grande se alcanza rápido */ else if (! pause1) gr1 += (t1 - gr1) * std::min (0.5f, std::max (t1 < 0.5f ? rZ1 : 0.f, r1K * (1 + std::max (0.f, gr1 - t1 - GAP0) * GAPK)));   // suelta lento en los vaivenes chicos, rápido en un cambio grande (frase fuerte → suave) else if (longPause) gr1 += (t1 - gr1) * rLong;
            // ---- etapa 2: compresor suave (ve la señal ya nivelada)
            const float e2 = e * (float) dbToGain (-2 * gr1); ms2 += (e2 - ms2) * m2K; const float l2 = 10 * std::log10 (ms2 + 1e-12f);
            const float th2 = -18 - 12 * s, ra2 = 1.5f + 2.5f * s;
            const float t2 = knee (l2 - th2, 10.f, 1 - 1 / ra2);
            hold += ((t2 > 2 ? 1.f : 0.f) - hold) * (t2 > 2 ? hK : hD);              // pico sostenido → suelta más lento
            const bool pause2 = lf < std::max (-50.f, th2 - 26);
            if (t2 > gr2) gr2 += (t2 - gr2) * a2K; else if (! pause2) gr2 += (t2 - gr2) * std::min (0.5f, std::max (t2 < 0.5f ? rZ2 : 0.f, (r2F + (r2S - r2F) * hold) * (1 + std::max (0.f, gr2 - t2 - 2) * 0.8f))); else if (longPause) gr2 += (t2 - gr2) * rLong;
            const float gr = std::min (24.f, (gr1 + gr2) * std::min (1.f, s * 8));    // al subir SQUEEZE desde 0 entra suave
            grM = std::max (grM, gr);
            const float g = std::pow (10.f, -gr / 20) * (1 + (gm - 1) * std::min (1.f, s * 8));
            // salida: señal retrasada 3 ms (look-ahead) × ganancia, mezcla paralela alineada
            const float yl0 = dl[0][(size_t) dp], yr0 = dl[1][(size_t) dp]; dl[0][(size_t) dp] = xl; dl[1][(size_t) dp] = xr; dp = (dp + 1) % lat;
            const float wl = yl0 * g, wr = yr0 * g;
            L[i] = yl0 + (wl - yl0) * wm; if (R) R[i] = yr0 + (wr - yr0) * wm;
        }
    }

private:
    static float knee (float ov, float w, float slope) { return ov <= -w / 2 ? 0.f : ov < w / 2 ? slope * (ov + w / 2) * (ov + w / 2) / (2 * w) : slope * ov; }
    double fs = 48000; int lat = 144, dp = 0;
    float m1K = 0, a1K = 0, r1K = 0, m2K = 0, a2K = 0, r2F = 0, r2S = 0, hK = 0, hD = 0;
    float rLong = 0, rZ1 = 0, rZ2 = 0; int pauseN = 0, pauseMax = 48000; float msF = 0, fK = 0, ms1 = 0, ms2 = 0, gr1 = 0, gr2 = 0, hold = 0, grM = 0, sq = 0.3f, gT = 1, mx = 1; bool on = true;
    Smooth sqS, gS, mxS; Biquad hp; std::vector<float> dl[2];
};

} // namespace dn
