// QUAD BLEND — compresión vocal en paralelo: cuatro motores analógicos distintos + la voz limpia.
//
//  ENERGY  · FET de ataque ultrarrápido en modo «todos los botones» (0,8 ms / 50 ms, curva que sobrecomprime, saturación FET asimétrica)
//  WARMTH  · válvula de mu variable, constante de tiempo 1 (0,2 ms / 300 ms, ratio que crece con el nivel, saturación push-pull)
//  BODY    · nivelador valvular de doble constante (25 ms / 1 s con recuperación dependiente del programa, saturación de válvula simple)
//  PUNCH   · compresor/limitador de diseño moderno en modo extremo (1 ms / 50 ms, limitación dura, armónicos controlados, presencia a 8 kHz)
//
// Los cuatro motores trabajan sobre la misma señal sobremuestreada ×2 (FIR de media banda de fase lineal).
// La voz limpia se retrasa exactamente lo mismo (31 muestras), así que las cinco rutas suman en fase.
// Las perillas solo controlan el nivel de retorno de cada ruta; la compresión interna no cambia.
//
// Calibración: con 1 kHz a −18 dBFS RMS cada motor reduce ≈1 dB y entrega el mismo nivel que la entrada.
#pragma once
#include "Common.h"

namespace dn {

// ---------------------------------------------------------------- sobremuestreo ×2 (media banda, Kaiser β=8, 63 coeficientes)
class HalfbandOS
{
public:
    static constexpr int N = 63, kLatency = 31;   // latencia total subida+bajada, en muestras de la frecuencia original
    HalfbandOS()
    {
        auto i0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double beta = 8.0, M = (N - 1) / 2.0; double sum = 0;
        for (int n = 0; n < N; ++n)
        {
            const double m = n - M, sinc = m == 0 ? 0.5 : std::sin (kPi * 0.5 * m) / (kPi * m), r = m / M;
            h[n] = sinc * i0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / i0 (beta); sum += h[n];
        }
        for (auto& c : h) c /= sum;
        nz = 0; for (int n = 0; n < N; ++n) if (std::fabs (h[n]) > 1e-12) { idx[nz] = n; co[nz] = h[n]; ++nz; }
        reset();
    }
    void reset() { std::fill (std::begin (bu), std::end (bu), 0.0); std::fill (std::begin (bd), std::end (bd), 0.0); pu = pd = 0; }
    // una muestra → dos muestras a 2·fs
    inline void up (float x, float& y0, float& y1) { push (bu, pu, 2.0 * x); y0 = (float) fir (bu, pu); push (bu, pu, 0.0); y1 = (float) fir (bu, pu); }
    // dos muestras a 2·fs → una muestra
    inline float down (float x0, float x1) { push (bd, pd, x0); const float y = (float) fir (bd, pd); push (bd, pd, x1); return y; }
private:
    static inline void push (double* b, int& p, double v) { p = (p + N - 1) % N; b[p] = v; b[p + N] = v; }
    inline double fir (const double* b, int p) const { double s = 0; for (int k = 0; k < nz; ++k) s += co[k] * b[p + idx[k]]; return s; }
    double h[N] {}, co[N] {}, bu[2 * N] {}, bd[2 * N] {}; int idx[N] {}, nz = 0, pu = 0, pd = 0;
};

class QuadBlend
{
public:
    enum { Energy = 0, Warmth, Body, Punch, kEngines };
    static constexpr int latency() { return HalfbandOS::kLatency; }

    // calibración (umbral dBFS del detector, compensación dB) medida con 1 kHz a −18 dBFS RMS: ≈1 dB de reducción y salida igualada
    float thr[kEngines] { -13.05f, -8.44f, -10.32f, -13.02f };
    float mk[kEngines]  { 1.62f, 1.33f, 1.37f, 1.54f };

    void prepare (double sampleRate)
    {
        fs = sampleRate; f2 = 2 * fs; auto k = [&] (double t) { return onePoleCoef (t, f2); };
        // ENERGY
        eAtk = k (0.0008); eRel = k (0.050); eRelSlow = k (0.180); eEnvR = k (0.008);
        // WARMTH: detector RMS corto + balística TC1
        wDet = k (0.0015); wAtk = k (0.0002); wRel = k (0.300);
        // BODY: detector RMS de 10 ms, ataque 25 ms, recuperación de 1 s que se alarga con la compresión sostenida
        bDet = k (0.010); bAtk = k (0.025); bRelF = k (1.0); bAtkS = k (0.6); bRelS = k (4.5); bMemA = k (1.5); bMemD = k (5.0);
        // PUNCH
        pAtk = k (0.001); pRel = k (0.050); pEnvR = k (0.006);
        // tono de cada motor (a 2·fs)
        auto bq = [&] (BqType t, double f, double q, double g) { return makeBiquad (t, f, f2, q, g); };
        for (int c = 0; c < 2; ++c)
        {
            ePres[c].c = bq (BqType::Peaking, 3400, 0.8, 1.6);
            wLow[c].c = bq (BqType::LowShelf, 90, 0.7, 0.8); wHigh[c].c = bq (BqType::HighShelf, 12000, 0.7, -1.2);
            bMid[c].c = bq (BqType::Peaking, 180, 0.7, 1.3); bLp[c].c = bq (BqType::LowPass, 15000, 0.6, 0);
            pPres[c].c = bq (BqType::Peaking, 8000, 0.7, 2.5);
        }
        dcK = (float) (1.0 - std::exp (-2 * kPi * 8.0 / f2));
        for (int e = 0; e < kEngines; ++e) mkG[e] = std::pow (10.f, mk[e] / 20);   // ganancias de compensación fijas: una sola vez
        wSm = onePoleCoef (0.02, fs);
        reset();
    }
    void reset()
    {
        os[0].reset(); os[1].reset(); dly.assign ((size_t) (2 * latency() + 2), 0.f); dp = 0;
        eEnv = 0; eGr = 0; wMs = 0; wGr = 0; bMs = 0; bGrF = 0; bGrS = 0; bMem = 0; pEnv = 0; pGr = 0;
        for (auto& d : dcs) d = 0;
        for (auto* a : { ePres, wLow, wHigh, bMid, bLp, pPres }) { a[0].reset(); a[1].reset(); }
        for (int e = 0; e < kEngines; ++e) wCur[e] = wTgt[e];
        cCur = cTgt; dCur = dTgt;
    }
    void setOn (bool o) { on = o; }
    // niveles de retorno 0–100 %
    void setLevels (float energy, float warmth, float body, float punch, float clean)
    { wTgt[0] = clampf (energy / 100.f, 0, 1); wTgt[1] = clampf (warmth / 100.f, 0, 1); wTgt[2] = clampf (body / 100.f, 0, 1); wTgt[3] = clampf (punch / 100.f, 0, 1); cTgt = clampf (clean / 100.f, 0, 1); }
    // DRIVE: cuánto se empuja la voz hacia los cuatro motores (dB). La salida de los motores se compensa igual,
    // así que solo cambia cuánto comprimen, no el volumen.
    void setDrive (float db) { dTgt = std::pow (10.f, clampf (db, -12, 36) / 20); }
    float getGR (int e) const { return grM[e]; }   // dB de reducción real de cada motor (máximo del bloque)

    void process (float* L, float* R, int n)
    {
        for (auto& g : grM) g = 0;
        const int D = latency(), DL = (int) dly.size() / 2;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            // voz limpia, retrasada lo mismo que los motores
            dly[(size_t) dp] = xl; dly[(size_t) (dp + DL)] = xr; const int rp = (dp - D + DL) % DL; const float dl = dly[(size_t) rp], dr = dly[(size_t) (rp + DL)]; dp = (dp + 1) % DL;
            if (! on) { L[i] = dl; if (R) R[i] = dr; continue; }
            for (int e = 0; e < kEngines; ++e) wCur[e] += (wTgt[e] - wCur[e]) * wSm;
            cCur += (cTgt - cCur) * wSm; dCur += (dTgt - dCur) * wSm;
            bool any = false;
            for (int e = 0; e < kEngines; ++e)
            {
                const bool a = wTgt[e] > 0 || wCur[e] > 1e-6f;
                if (! a) wCur[e] = 0;
                if (a && ! act[e]) resetEngine (e);
                act[e] = a; any |= a;
            }
            if (! any)   // los cuatro motores en 0 %: solo la voz limpia (retrasada); los sobremuestreadores arrancan limpios después
            { if (osLive) { os[0].reset(); os[1].reset(); osLive = false; } L[i] = dl * cCur; if (R) R[i] = dr * cCur; grM[0] = std::max (grM[0], 0.f); continue; }
            osLive = true;

            float ul[2], ur[2]; os[0].up (xl * dCur, ul[0], ul[1]); os[1].up (xr * dCur, ur[0], ur[1]);
            float sl[2], sr[2];
            for (int h = 0; h < 2; ++h)
            {
                float a = ul[h], b = ur[h], yl = 0, yr = 0, ol, orr;
                // un motor en 0 % no suena: no se calcula (al volver a subirlo arranca limpio)
                if (act[0]) { energy (a, b, ol, orr); yl += ol * wCur[0]; yr += orr * wCur[0]; }
                if (act[1]) { warmth (a, b, ol, orr); yl += ol * wCur[1]; yr += orr * wCur[1]; }
                if (act[2]) { body   (a, b, ol, orr); yl += ol * wCur[2]; yr += orr * wCur[2]; }
                if (act[3]) { punch  (a, b, ol, orr); yl += ol * wCur[3]; yr += orr * wCur[3]; }
                sl[h] = yl; sr[h] = yr;
            }
            const float inv = 1 / dCur, cl = os[0].down (sl[0], sl[1]) * inv, cr = os[1].down (sr[0], sr[1]) * inv;
            L[i] = cl + dl * cCur; if (R) R[i] = cr + dr * cCur;
            grM[0] = std::max (grM[0], eGr); grM[1] = std::max (grM[1], wGr); grM[2] = std::max (grM[2], bGr()); grM[3] = std::max (grM[3], pGr);
        }
    }

    // ---- curvas estáticas (dB de reducción para un exceso sobre el umbral) — públicas para las pruebas y la interfaz
    // FET «todos los botones»: rodilla dura y pendiente > 1 a partir de unos dB (la salida baja cuando la entrada sube)
    static float curveEnergy (float ov) { if (ov <= -1) return 0; if (ov < 1) return 0.95f * (ov + 1) * (ov + 1) / 4; return 0.95f * ov + 0.12f * std::max (0.f, ov - 4); }
    // mu variable: la ratio crece con el nivel (≈1,5:1 al empezar, >10:1 muy arriba), rodilla de 20 dB
    static float curveWarmth (float ov) { const float W = 20, x = ov + W / 2; if (x <= 0) return 0; if (x < W) return 0.9f * x * x / (2 * W); return 0.9f * (x - W / 2); }
    // nivelador: rodilla ancha, ratio variable ≈3:1 → 5:1
    static float curveBody (float ov) { const float W = 16, x = ov + W / 2; if (x <= 0) return 0; if (x < W) return 0.8f * x * x / (2 * W); return 0.8f * (x - W / 2); }
    // modo extremo: limitación casi infinita con rodilla de 1 dB
    static float curvePunch (float ov) { if (ov <= -0.5f) return 0; if (ov < 0.5f) return 0.985f * (ov + 0.5f) * (ov + 0.5f) / 2; return 0.985f * ov; }

private:
    void resetEngine (int e)
    {
        if (e == 0) { eEnv = 0; eGr = 0; ePres[0].reset(); ePres[1].reset(); dcs[0] = dcs[1] = 0; }
        if (e == 1) { wMs = 0; wGr = 0; wLow[0].reset(); wLow[1].reset(); wHigh[0].reset(); wHigh[1].reset(); dcs[2] = dcs[3] = 0; }
        if (e == 2) { bMs = 0; bGrF = 0; bGrS = 0; bMem = 0; bMid[0].reset(); bMid[1].reset(); bLp[0].reset(); bLp[1].reset(); dcs[4] = dcs[5] = 0; }
        if (e == 3) { pEnv = 0; pGr = 0; pPres[0].reset(); pPres[1].reset(); dcs[6] = dcs[7] = 0; }
    }
    bool act[kEngines] { true, true, true, true }, osLive = true; float mkG[kEngines] { 1, 1, 1, 1 };
    static inline float db (float x) { return 20 * std::log10 (x + 1e-9f); }
    static inline float g (float grDb) { return std::pow (10.f, -grDb / 20); }
    inline float dcBlock (int k, float x) { dcs[k] += (x - dcs[k]) * dcK; return x - dcs[k]; }

    // ENERGY — FET: detector de pico sobre la entrada, saturación asimétrica que crece con la reducción
    void energy (float a, float b, float& oa, float& ob)
    {
        const float pk = std::max (std::fabs (a), std::fabs (b)); eEnv = pk > eEnv ? pk : eEnv + (pk - eEnv) * eEnvR;
        const float t = curveEnergy (db (eEnv) - thr[0]);
        eGr += (t - eGr) * (t > eGr ? eAtk : eRel + (eRelSlow - eRel) * std::min (1.f, eGr / 12));
        const float G = g (eGr), d = 2.8f + 0.10f * eGr;
        auto sat = [d] (float x) { const float u = d * (x + 0.18f * x * x); return std::tanh (u) / d; };
        float ya = sat (a * G), yb = sat (b * G);
        ya = dcBlock (0, ePres[0].process (ya)); yb = dcBlock (1, ePres[1].process (yb));
        const float M = mkG[0]; oa = ya * M; ob = yb * M;
    }
    // WARMTH — mu variable: detector RMS rápido, ataque 0,2 ms, liberación 300 ms, saturación push-pull (impares) muy suave
    void warmth (float a, float b, float& oa, float& ob)
    {
        wMs += (std::max (a * a, b * b) - wMs) * wDet;
        const float t = curveWarmth (10 * std::log10 (2 * wMs + 1e-12f) - thr[1]);
        wGr += (t - wGr) * (t > wGr ? wAtk : wRel);
        const float G = g (wGr), d = 1.7f + 0.06f * wGr;
        auto sat = [d] (float x) { const float u = d * (x + 0.04f * x * x); return std::tanh (u) / d; };
        float ya = wHigh[0].process (wLow[0].process (sat (a * G))), yb = wHigh[1].process (wLow[1].process (sat (b * G)));
        ya = dcBlock (2, ya); yb = dcBlock (3, yb);
        const float M = mkG[1]; oa = ya * M; ob = yb * M;
    }
    // BODY — nivelador: RMS de 10 ms, ataque 25 ms, recuperación de 1 s + componente lenta que crece cuanto más tiempo comprime
    float bGr() const { return 0.65f * bGrF + 0.35f * bGrS; }
    void body (float a, float b, float& oa, float& ob)
    {
        bMs += (std::max (a * a, b * b) - bMs) * bDet;
        const float t = curveBody (10 * std::log10 (2 * bMs + 1e-12f) - thr[2]);
        const float relF = bRelF * (1 - 0.6f * bMem);                                  // con memoria, la recuperación rápida también se alarga
        bGrF += (t - bGrF) * (t > bGrF ? bAtk : relF);
        bGrS += (t - bGrS) * (t > bGrS ? bAtkS : bRelS);
        { const float m = t > 1 ? std::min (1.f, t / 8) : 0.f; bMem += (m - bMem) * (m > bMem ? bMemA : bMemD); }
        const float G = g (bGr()), d = 2.0f + 0.05f * bGr();
        auto sat = [d] (float x) { const float u = d * (x + 0.14f * x * x); return std::tanh (u) / d; };          // válvula simple: pares
        float ya = bLp[0].process (bMid[0].process (sat (a * G))), yb = bLp[1].process (bMid[1].process (sat (b * G)));
        ya = dcBlock (4, ya); yb = dcBlock (5, yb);
        const float M = mkG[2]; oa = ya * M; ob = yb * M;
    }
    // PUNCH — limitación extrema: detector de pico, 1 ms / 50 ms, 2.º + 3.er armónico controlados, presencia a 8 kHz
    void punch (float a, float b, float& oa, float& ob)
    {
        const float pk = std::max (std::fabs (a), std::fabs (b)); pEnv = pk > pEnv ? pk : pEnv + (pk - pEnv) * pEnvR;
        const float t = curvePunch (db (pEnv) - thr[3]);
        pGr += (t - pGr) * (t > pGr ? pAtk : pRel);
        const float G = g (pGr);
        auto sat = [] (float x) { const float u = 2.4f * (x + 0.06f * x * x - 0.10f * x * x * x); return std::tanh (u) / 2.4f; };
        float ya = pPres[0].process (sat (a * G)), yb = pPres[1].process (sat (b * G));
        ya = dcBlock (6, ya); yb = dcBlock (7, yb);
        const float M = mkG[3]; oa = ya * M; ob = yb * M;
    }

    double fs = 48000, f2 = 96000; bool on = true;
    HalfbandOS os[2]; std::vector<float> dly; int dp = 0;
    float eEnvR = 0, pEnvR = 0, eAtk = 0, eRel = 0, eRelSlow = 0, eEnv = 0, eGr = 0;
    float wDet = 0, wAtk = 0, wRel = 0, wMs = 0, wGr = 0;
    float bDet = 0, bAtk = 0, bRelF = 0, bAtkS = 0, bRelS = 0, bMemA = 0, bMemD = 0, bMs = 0, bGrF = 0, bGrS = 0, bMem = 0;
    float pAtk = 0, pRel = 0, pEnv = 0, pGr = 0;
    Biquad ePres[2], wLow[2], wHigh[2], bMid[2], bLp[2], pPres[2];
    float dcs[8] {}, dcK = 0, wSm = 0.001f;
    float wTgt[kEngines] {}, wCur[kEngines] {}, cTgt = 1, cCur = 1, dTgt = 1, dCur = 1, grM[kEngines] {};
};

} // namespace dn
