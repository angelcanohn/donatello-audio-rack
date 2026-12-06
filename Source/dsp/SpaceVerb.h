// SPACE — motor algorítmico (reemplazo de la convolución de TRIPLE SPACE).
// Escuela de diseño de las reverbs digitales clásicas (Lexicon / EMT / Valhalla): técnicas públicas, código propio.
//  · Difusión de entrada: allpass en serie → la cola arranca lisa, sin «ecos sueltos»
//  · Primeras reflexiones: las mismas tablas de cada espacio (posición, nivel, paneo), con un pequeño difusor estéreo
//  · Tanque: 16 líneas de retardo realimentadas con mezcla ortogonal (Hadamard) → densidad alta, sin timbre metálico
//  · Modulación lenta e independiente en cada línea (interpolación Hermite) → cola sedosa y viva, sin granulado
//  · Amortiguación de 3 bandas por línea → graves / medios / agudos con su propio tiempo (los agudos mueren antes)
//  · Salidas L/R con patrones ortogonales → estéreo ancho y decorrelado, compatible en mono
//  · Nivel calibrado contra el motor anterior: cada capa conserva su sonoridad y su proporción de reflexiones/cola
// Coste fijo: una cola de 10 s cuesta lo mismo que una de 0,5 s. Los cambios de DECAY / SIZE no regeneran nada.
#pragma once
#include "Common.h"
#include "TripleSpace.h"
#include <array>
#include <vector>

namespace dn {

#ifndef ROOMLAP
#define ROOMLAP 1.0
#endif
#ifndef ROOMDK
#define ROOMDK 1.8
#endif
#ifndef ROOMMOD
#define ROOMMOD 0.32
#endif
class SpaceLayer
{
public:
    static constexpr int N = 16;
    struct Kind { double rt, lowMult, hiMult, xLo, xHi, apG, modMs, modHz0, modHz1, onset, erW, erFrac; std::array<double, N> dMs; std::array<double, 6> apMs; int nAp; double rtCal, calT, lapK; };
    static const Kind& kind (int k)
    {
        static const Kind K[3] = {
            // ROOM: líneas cortas, reflexiones marcadas, agudos que caen pronto
            { 0.4, 1.0, 0.45, 250, 3800, 0.55, ROOMMOD, 0.31, 0.87, 0.000, 0.7, 0.12,
              { 6.088, 6.825, 7.734, 8.469, 9.470, 10.604, 11.637, 13.169, 14.771, 16.598, 17.991, 20.259, 22.409, 25.776, 28.631, 31.093 }, { 1.13, 1.73, 2.63, 3.91, 0, 0 }, 4, 1.17, 3.2046, ROOMLAP },
            // PLATE: sin reflexiones, difusión muy alta, brillante, modulación más marcada
            { 1.5, 0.85, 0.72, 250, 5200, 0.70, 0.45, 0.23, 1.13, 0.000, 0.0, 0.00,
              { 8.487, 9.583, 10.674, 12.040, 13.315, 14.944, 17.302, 19.122, 21.743, 24.629, 27.552, 31.779, 35.871, 41.298, 45.971, 52.241 }, { 0.83, 1.27, 1.97, 3.07, 4.39, 6.03 }, 6, 1.06, 3.9677, 1.0 },
            // HALL: líneas largas, arranque más lento, agudos oscuros, modulación amplia y lenta
            { 3.0, 1.1, 0.40, 250, 3400, 0.66, 0.36, 0.11, 0.53, 0.010, 0.5, 0.07,
              { 21.700, 24.331, 26.873, 29.712, 34.078, 37.953, 42.008, 46.539, 51.009, 56.613, 63.212, 69.769, 79.965, 87.745, 99.525, 108.792 }, { 1.71, 2.53, 3.79, 5.61, 8.27, 12.13 }, 6, 1.20, 4.4583, 1.0 } };
        return K[std::clamp (k, 0, 2)];
    }

    void prepare (double sampleRate, int kindIdx)
    {
        fs = sampleRate; kd = std::clamp (kindIdx, 0, 2); const Kind& K = kind (kd);
        const int maxLine = (int) std::ceil ((K.dMs[N - 1] * 4.2 * (kd == 0 ? ROOMDK : 1.0) + K.modMs * 2 + 2) * fs / 1000.0) + 8;
        lineLen = 1; while (lineLen < maxLine) lineLen <<= 1; lineMask = lineLen - 1;
        for (auto& l : line) l.assign ((size_t) lineLen, 0.f);
        lapLen = 1; while (lapLen < (int) std::ceil (LAPMS * 2.5 * 4.2 * fs / 1000.0) + 4) lapLen <<= 1; lapMask = lapLen - 1; for (auto& a : lap) a.assign ((size_t) lapLen, 0.f);
        preLen = 1; while (preLen < (int) (0.5 * fs)) preLen <<= 1; pre.assign ((size_t) preLen, 0.f);
        erLen = 1; while (erLen < (int) (2.2 * fs)) erLen <<= 1; erBuf.assign ((size_t) erLen, 0.f);
        for (int a = 0; a < 6; ++a) { int L2 = 1; while (L2 < (int) std::ceil (K.apMs[(size_t) a] * 2.2 * fs / 1000.0) + 4) L2 <<= 1; ap[a].assign ((size_t) L2, 0.f); }
        { int L2 = 1; while (L2 < (int) std::ceil (3.5 * 3.3 * fs / 1000.0) + 4) L2 <<= 1; for (int c = 0; c < 2; ++c) for (int a = 0; a < 2; ++a) { erAp[c][a].assign ((size_t) L2, 0.f); oAp[c][a].assign ((size_t) L2, 0.f); } }
        { const double om[2][2] = { { 1.37, 3.71 }, { 2.23, 5.09 } }; for (int c = 0; c < 2; ++c) for (int a = 0; a < 2; ++a) oApD[c][a] = std::max (1, (int) std::lround (om[c][a] * fs / 1000.0)); }
        Xorshift r (1234u + (uint32_t) kd * 77u);
        for (int i = 0; i < N; ++i) { phase[i] = r.next01(); rate[i] = RATEK * (K.modHz0 + (K.modHz1 - K.modHz0) * ((double) ((i * 7) % N) / (N - 1))); phase2[i] = r.next01(); }
        for (int i = 0; i < N; ++i) { sIn[i] = (i * 7 + 3) % 5 < 2 ? -1.f : 1.f; }
        { static const float PL[N] = { 1, -1, -1, 1, -1, 1, -1, 1, -1, -1, 1, 1, 1, 1, 1, 1 }, PR[N] = { 1, 1, -1, -1, 1, -1, 1, -1, 1, -1, -1, 1, 1, 1, 1, 1 };   // funciones «bent»: igual de lejos de todas las filas de Hadamard, L ⟂ R
          for (int i = 0; i < N; ++i) { sL[i] = PL[i]; sR[i] = PR[i]; } }
        reset(); cfgDirty = true;
    }
    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.f);
        for (auto& a : lap) std::fill (a.begin(), a.end(), 0.f); lapW = 0; modCnt = 0; for (int i = 0; i < N; ++i) { dCur[i] = (float) dS[i]; dStep[i] = 0; }
        std::fill (pre.begin(), pre.end(), 0.f); std::fill (erBuf.begin(), erBuf.end(), 0.f);
        for (auto& a : ap) std::fill (a.begin(), a.end(), 0.f);
        for (auto& c : erAp) for (auto& a : c) std::fill (a.begin(), a.end(), 0.f);
        for (auto& c : oAp) for (auto& a : c) std::fill (a.begin(), a.end(), 0.f);
        for (int i = 0; i < N; ++i) { lpLo[i] = lpHi[i] = 0; }
        wp = pw = ew = 0; for (int a = 0; a < 6; ++a) apW[a] = 0; for (auto& c : erApW) c[0] = c[1] = 0;
    }
    // rt: tiempo de reverberación (s) de esta capa · size: × tamaño · erLvl: × reflexiones · dist 0…1 · lo/hi: × tiempo de graves / agudos
    // preSec: pre-delay propio · kDecay: DECAY general (para colocar las reflexiones como antes) · level: peso final de la capa (0 = apagada)
    void set (double rt, double size, double erLvl, double dist, double lo, double hi, double preSec, double kDecay, double level)
    {
        if (rt != cRt || size != cSize || erLvl != cEr || dist != cDist || lo != cLo || hi != cHi || preSec != cPre || kDecay != cK || level != cLvl)
        { cRt = rt; cSize = size; cEr = erLvl; cDist = dist; cLo = lo; cHi = hi; cPre = preSec; cK = kDecay; cLvl = level; cfgDirty = true; }
    }
    bool active() const { return cLvl > 0; }

    // in: envío mono (ya filtrado) · suma su salida en oL / oR
    void process (const float* in, float* oL, float* oR, int n)
    {
        if (cLvl <= 0) return;
        if (cfgDirty) configure();
        const Kind& K = kind (kd);
        for (int s = 0; s < n; ++s)
        {
            // pre-delay propio (+ arranque lento del HALL)
            pre[(size_t) pw] = in[s]; const float x = pre[(size_t) ((pw - preD) & (preLen - 1))]; pw = (pw + 1) & (preLen - 1);
            // primeras reflexiones (sin difundir) desde un búfer propio
            erBuf[(size_t) ew] = x; float eL = 0, eR = 0;
            for (int t = 0; t < nEr; ++t) { const float v = erBuf[(size_t) ((ew - erD[t]) & (erLen - 1))]; eL += v * erGL[t]; eR += v * erGR[t]; }
            ew = (ew + 1) & (erLen - 1);
            if (nEr) { eL = erDiff (0, eL); eR = erDiff (1, eR); }
            // difusión de entrada
            float d = x; for (int a = 0; a < K.nAp; ++a) d = allpass (a, d, K.apG);
            const float tIn = d * inG;
            // modulación: se recalcula cada 16 muestras y se interpola en línea recta (es lenta: no cambia el sonido, ahorra CPU)
            if (--modCnt <= 0)
            {
                modCnt = 16;
                for (int i = 0; i < N; i += 2)
                {
                    phase[i] += rate[i] * 16 / fs; if (phase[i] >= 1) phase[i] -= 1; phase2[i] += rate[i] * 0.371 * 16 / fs; if (phase2[i] >= 1) phase2[i] -= 1;
                    const float target = (float) (dS[i] + modS * (0.7 * fastSin (phase[i]) + 0.3 * fastSin (phase2[i])));
                    dStep[i] = (target - dCur[i]) * (1.f / 16);
                }
            }
            // tanque: lectura modulada (Hermite) → difusor interno → amortiguación de 3 bandas → Hadamard → escritura
            float y[N], f[N]; float L = 0, R = 0;
            for (int i = 0; i < N; ++i)
            {
                const float* b = line[i].data(); float yy;
                if (i & 1) yy = b[(wp - dInt[i]) & lineMask];                                   // líneas impares: retardo fijo (lectura directa)
                else
                {   // líneas pares: moduladas, con interpolación Hermite
                    dCur[i] += dStep[i]; const float dd = dCur[i]; const int di = (int) dd; const float fr = 1.f - (dd - (float) di);
                    const int i0 = wp - di - 1;
                    const float xm1 = b[(i0 - 1) & lineMask], x0 = b[i0 & lineMask], x1 = b[(i0 + 1) & lineMask], x2 = b[(i0 + 2) & lineMask];
                    const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2 * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
                    yy = ((c3 * fr + c2) * fr + c1) * fr + x0;
                }
                {   // difusor dentro del lazo: multiplica la densidad en cada vuelta y separa las resonancias (sin timbre metálico)
                    float* ab = lap[i].data(); const float z = ab[(lapW - lapD[i]) & lapMask], v = yy + LAPG * z; ab[lapW] = v; yy = z - LAPG * v;
                }
                y[i] = yy;
                lpLo[i] += (yy - lpLo[i]) * kLo; lpHi[i] += (yy - lpHi[i]) * kHi;
                const float lowP = lpLo[i], highP = yy - lpHi[i], midP = yy - lowP - highP;
                f[i] = gLo[i] * lowP + gMid[i] * midP + gHi[i] * highP;
                L += sL[i] * yy; R += sR[i] * yy;
            }
            lapW = (lapW + 1) & lapMask;
            hadamard16 (f);
            for (int i = 0; i < N; ++i) line[i][(size_t) wp] = f[i] * 0.25f + tIn * sIn[i] + 1e-20f;   // 0,25 = 1/√16 (ortonormal)
            wp = (wp + 1) & lineMask;
            if (kd == 0) { L = outDiff (0, L); R = outDiff (1, R); }   // ROOM: decorrelador de salida (separa L y R sin cambiar el color)
            oL[s] += (L * outT + eL * outE) * lvl; oR[s] += (R * outT + eR * outE) * lvl;
        }
    }

private:
    static float fastSin (double ph) { const double x = ph * 2 - 1; return (float) (4 * x * (1 - std::abs (x))); }   // parábola: suficiente para una LFO lenta
    static void hadamard16 (float* v) { for (int h = 1; h < N; h <<= 1) for (int i = 0; i < N; i += h * 2) for (int j = i; j < i + h; ++j) { const float a = v[j], b = v[j + h]; v[j] = a + b; v[j + h] = a - b; } }
    float allpass (int a, float x, double g)
    {
        auto& b = ap[a]; const int m = (int) b.size() - 1; int& w = apW[a];
        const float z = b[(size_t) ((w - apD[a]) & m)], v = x + (float) g * z; b[(size_t) w] = v; w = (w + 1) & m; return z - (float) g * v;
    }
    float outDiff (int c, float x)
    {
        for (int a = 0; a < 2; ++a) { auto& b = oAp[c][a]; const int m = (int) b.size() - 1; int& w = oApW[c][a];
            const float z = b[(size_t) ((w - oApD[c][a]) & m)], v = x + 0.55f * z; b[(size_t) w] = v; w = (w + 1) & m; x = z - 0.55f * v; }
        return x;
    }
    float erDiff (int c, float x)
    {
        for (int a = 0; a < 2; ++a) { auto& b = erAp[c][a]; const int m = (int) b.size() - 1; int& w = erApW[c][a];
            const float z = b[(size_t) ((w - erApD[c][a]) & m)], v = x + erApG * z; b[(size_t) w] = v; w = (w + 1) & m; x = z - erApG * v; }
        return x;
    }
    void configure()
    {
        cfgDirty = false; const Kind& K = kind (kd); const auto& P = tsSpaces()[(size_t) kd];
        const double sz = std::clamp (cSize, 0.25, 4.0), rt = std::max (0.05, cRt * K.rtCal);
        const double loM = K.lowMult * std::clamp (cLo, 0.25, 4.0), hiM = std::clamp (K.hiMult * cHi, 0.1, 1.6);
        double dMean = 0;
        for (int i = 0; i < N; ++i)
        {
            lapD[i] = std::max (1, (int) std::lround (LAPMS * K.lapK * (0.35 + 0.65 * ((i * 5) % N) / (double) (N - 1)) * std::sqrt (sz) * fs / 1000.0));
            dS[i] = K.dMs[(size_t) i] * (kd == 0 ? ROOMDK : 1.0) * sz * fs / 1000.0; dMean += (dS[i] + lapD[i]) / N;
            const double D = dS[i] + lapD[i];
            gMid[i] = (float) std::pow (10.0, -3 * D / (rt * fs)); gLo[i] = (float) std::pow (10.0, -3 * D / (rt * loM * fs)); gHi[i] = (float) std::pow (10.0, -3 * D / (rt * hiM * fs));
        }
        for (int i = 0; i < N; ++i) { if (dCur[i] <= 0) dCur[i] = (float) dS[i]; dInt[i] = std::max (1, (int) std::lround (dS[i])); }
        kLo = (float) (1 - std::exp (-2 * kPi * K.xLo / fs)); kHi = (float) (1 - std::exp (-2 * kPi * std::min (K.xHi, fs * 0.4) / fs));
        modS = K.modMs * MODK * 1.4 * std::sqrt (sz) * fs / 1000.0;   // la mitad de las líneas moduladas, un poco más de profundidad
        for (int a = 0; a < K.nAp; ++a) apD[a] = std::max (1, (int) std::lround (K.apMs[(size_t) a] * std::sqrt (sz) * (1 + cDist * 0.6) * fs / 1000.0));
        const double erApMs[2][2] = { { 0.71, 1.93 }, { 0.89, 2.47 } };
        const double erK = kd == 2 ? 3.2 : 1.0; erApG = kd == 2 ? 0.62f : 0.5f;
        for (int c = 0; c < 2; ++c) for (int a = 0; a < 2; ++a) erApD[c][a] = std::max (1, (int) std::lround (erApMs[c][a] * erK * fs / 1000.0));
        preD = std::min (preLen - 1, (int) std::lround ((std::max (0.0, cPre) + K.onset * (1 + cDist * 9)) * fs));
        // primeras reflexiones (misma colocación que el motor anterior)
        nEr = 0; double eE = 0; const double eg = std::max (0.0, cEr) * (1 - 0.6 * cDist);
        if (K.erW > 0 && eg > 0)
            for (auto& e : P.er)
            {
                if (nEr >= kMaxEr) break;
                const int dd = (int) std::lround (e[0] * std::pow (std::max (0.05, cK), 0.35) * sz * (1 + cDist * 0.8) * fs); if (dd <= 0 || dd >= erLen) continue;
                erD[nEr] = dd; erGL[nEr] = (float) (e[1] * std::sqrt ((1 - e[2]) / 2) * 1.41); erGR[nEr] = (float) (e[1] * std::sqrt ((1 + e[2]) / 2) * 1.41);
                eE += (double) erGL[nEr] * erGL[nEr] + (double) erGR[nEr] * erGR[nEr]; ++nEr;
            }
        // nivel: cada capa con energía total 2 (como la IR normalizada de antes) y la misma proporción reflexiones / cola
        const double r0 = K.erFrac / std::max (1e-9, 1 - K.erFrac), r = K.erW > 0 ? r0 * eg * eg : 0.0, tailF = 1 / (1 + r), erF = r / (1 + r);
        const double rtEff = rt * (0.15 * std::min (loM, 2.0) + 0.55 + 0.30 * hiM);
        outT = (float) (kTail * K.calT * std::sqrt (tailF * dMean / (rtEff * fs)) * std::pow (std::max (0.05, cRt) / K.rt, 0.25) * std::pow (sz, -0.16)
                    * std::exp (-0.0214 * std::log (std::max (0.05, cRt) / K.rt) - 0.0546 * std::log (sz) + 0.0892 * std::log (std::max (0.05, cRt) / K.rt) * std::log (sz)));   // corrección medida (DECAY × SIZE): mismo nivel en todo el rango
        outE = eE > 0 ? (float) std::sqrt (2 * erF / eE) : 0.f;
        inG = 0.25f; lvl = (float) cLvl;
    }

    static constexpr int kMaxEr = 24;
    static inline float LAPG = 0.6f; static inline double LAPMS = 6.0, MODK = 1.0, RATEK = 1.0;
    std::array<std::vector<float>, N> lap; int lapLen = 1, lapMask = 0, lapW = 0, lapD[N] {}; float dCur[N] {}, dStep[N] {}; int dInt[N] {}, modCnt = 0;
    static inline double kTail = 1.0;   // calibración de la cola (se ajusta contra el motor anterior en las pruebas)
    double fs = 48000; int kd = 0;
    std::array<std::vector<float>, N> line; int lineLen = 0, lineMask = 0, wp = 0;
    std::vector<float> pre; int preLen = 1, pw = 0, preD = 0;
    std::vector<float> erBuf; int erLen = 1, ew = 0, nEr = 0, erD[kMaxEr] {}; float erGL[kMaxEr] {}, erGR[kMaxEr] {};
    std::vector<float> ap[6]; int apD[6] {}, apW[6] {};
    std::vector<float> erAp[2][2]; int erApD[2][2] {}, erApW[2][2] {}; float erApG = 0.5f;
    std::vector<float> oAp[2][2]; int oApD[2][2] {}, oApW[2][2] {};
    double dS[N] {}, phase[N] {}, phase2[N] {}, rate[N] {}, modS = 0;
    float gLo[N] {}, gMid[N] {}, gHi[N] {}, lpLo[N] {}, lpHi[N] {}, kLo = 0, kHi = 0, sIn[N] {}, sL[N] {}, sR[N] {}, outT = 0, outE = 0, inG = 0.25f, lvl = 0;
    double cRt = -1, cSize = -1, cEr = -1, cDist = -1, cLo = -1, cHi = -1, cPre = -1, cK = -1, cLvl = 0; bool cfgDirty = true;
public:
    static void setTailCal (double k) { kTail = k; }
    static void setLap (float g, double ms) { LAPG = g; LAPMS = ms; }
    static void setMod (double k, double r) { MODK = k; RATEK = r; }
};

// Las tres capas juntas, con los mismos controles que TRIPLE SPACE (TSShape)
class SpaceVerb
{
public:
    void prepare (double sampleRate, int maxBlock) { for (int k = 0; k < 3; ++k) layer[k].prepare (sampleRate, k); tmp.assign ((size_t) std::max (16, maxBlock), 0.f); }
    void reset() { for (auto& l : layer) l.reset(); }
    void set (const TSShape& X)
    {
        const auto& S = tsSpaces(); double wsum = 0; for (int s = 0; s < 3; ++s) wsum += S[(size_t) s].w * std::max (0.0, X.w[s]);
        for (int s = 0; s < 3; ++s)
        {
            const double lv = wsum > 0 && X.w[s] > 0 ? std::sqrt (S[(size_t) s].w * X.w[s] / wsum) : 0.0;
            layer[s].set (S[(size_t) s].rt * X.k * X.dk[s], X.size * X.sz[s], X.er, X.dist, X.lo, X.hi, X.pre[s], X.k * X.dk[s], lv);
        }
    }
    // in: envío mono · out: estéreo húmedo (se sobrescribe)
    void process (const float* in, float* oL, float* oR, int n)
    {
        std::fill (oL, oL + n, 0.f); std::fill (oR, oR + n, 0.f);
        for (auto& l : layer) if (l.active()) l.process (in, oL, oR, n);
    }
    SpaceLayer layer[3];
private:
    std::vector<float> tmp;
};

} // namespace dn
