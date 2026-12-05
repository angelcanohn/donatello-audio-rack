// TRIPLE SPACE — Room (0,4 s) + Plate (1,5 s) + Hall (3 s) en paralelo.
// Las tres respuestas al impulso se generan aquí (deterministas, sin resonancias metálicas) y se suman en una sola convolución.
#pragma once
#include "Common.h"

namespace dn {

struct TSSpace { double rt, att, f0, f1, w, erW, lowRt; std::vector<std::array<double, 3>> er; };

inline const std::array<TSSpace, 3>& tsSpaces()
{
    static const std::array<TSSpace, 3> S {{
        { 0.4, 0.002, 9500, 2600, 0.50, 0.7, 1.0, { {.0031,.62,-.6},{.0047,.55,.7},{.0068,.5,-.2},{.0089,.46,.45},{.0112,.42,-.75},{.0136,.38,.15},{.0158,.35,.8},{.0181,.31,-.4},{.0207,.29,.3},{.0233,.26,-.85},{.0262,.23,.6},{.0291,.2,-.1},{.0324,.18,.9},{.0359,.16,-.55},{.0397,.14,.25},{.0438,.12,-.3} } },
        { 1.5, 0.0015, 15000, 5200, 0.42, 0.0, 0.85, {} },
        { 3.0, 0.045, 8200, 1700, 0.62, 0.5, 1.1, { {.0118,.42,-.7},{.0163,.38,.65},{.0221,.33,-.25},{.0287,.3,.8},{.0352,.27,-.55},{.0431,.23,.35},{.0517,.2,-.85},{.0602,.17,.5},{.0694,.15,-.15},{.0788,.13,.7},{.0893,.11,-.45} } } }};
    return S;
}

// Controles avanzados que cambian la respuesta al impulso. Con los valores por defecto (todo a 1) la IR es idéntica a la de siempre.
struct TSShape
{
    double k = 1;                       // DECAY
    double w[3] = { 1, 1, 1 };          // nivel de ROOM / PLATE / HALL (×)
    double size = 1;                    // tamaño: separa las primeras reflexiones
    double er = 1;                      // nivel de las primeras reflexiones (×)
    double dist = 0;                    // distancia 0…1: arranque más suave y reflexiones más lejanas
    double lo = 1, hi = 1;              // decaimiento de graves / agudos (× tiempo)
    double dk[3] = { 1, 1, 1 };         // DECAY de cada capa (× DECAY general)
    double sz[3] = { 1, 1, 1 };         // SIZE de cada capa (×)
    double pre[3] = { 0, 0, 0 };        // PRE-DELAY propio de cada capa (segundos, se suma al general)
    bool operator== (const TSShape& o) const { bool e = k == o.k && w[0] == o.w[0] && w[1] == o.w[1] && w[2] == o.w[2] && size == o.size && er == o.er && dist == o.dist && lo == o.lo && hi == o.hi;
        for (int s = 0; s < 3 && e; ++s) e = dk[s] == o.dk[s] && sz[s] == o.sz[s] && pre[s] == o.pre[s]; return e; }
    bool operator!= (const TSShape& o) const { return ! (*this == o); }
};

// Genera un espacio (L/R) normalizado en energía
inline void tsComponent (double fs, const TSSpace& P, double k, uint32_t seed, std::vector<float>& L, std::vector<float>& R, const TSShape& X = {})
{
    const double rt = P.rt * k * 1.07; const size_t len = (size_t) std::ceil ((rt * (X.lo > 1 ? X.lo : 1.0) * 1.12 + 0.06) * fs);
    L.assign (len, 0.f); R.assign (len, 0.f); Xorshift rnd (seed); auto g = [&] { return (rnd.next01() + rnd.next01() + rnd.next01() - 1.5) * 1.4142; };
    const double dec = std::exp (-6.9078 / (rt * fs)), lowDec = std::exp (-6.9078 / (rt * P.lowRt * X.lo * fs)), qd = std::exp (-1.0 / (P.att * (1 + X.dist * 9) * fs)), lb = 1 - std::exp (-2 * kPi * 250 / fs), tau = rt * 0.45 * X.hi;
    double env = 1, envL = 1, yL = 0, yR = 0, zL = 0, zR = 0, bL = 0, bR = 0, q = 1, a = 0;
    for (size_t i = 0; i < len; ++i)
    {
        if ((i & 63) == 0) { double fc = P.f1 + (P.f0 - P.f1) * std::exp (-(double) i / fs / tau); if (X.hi != 1) fc = std::min (fc * std::sqrt (X.hi), fs * 0.45); a = 1 - std::exp (-2 * kPi * fc / fs); }
        const double bu = 1 - q; q *= qd;
        const double c = g() * 0.32, nl = g() * 0.95 + c, nr = g() * 0.95 + c;
        yL += a * (nl - yL); yR += a * (nr - yR); zL += a * (yL - zL); zR += a * (yR - zR);
        bL += lb * (zL - bL); bR += lb * (zR - bR);
        L[i] = (float) (((zL - bL) * env + bL * envL) * bu); R[i] = (float) (((zR - bR) * env + bR * envL) * bu); env *= dec; envL *= lowDec;
    }
    for (auto& e : P.er)
    {
        const size_t i0 = (size_t) std::lround (e[0] * std::pow (k, 0.35) * X.size * (1 + X.dist * 0.8) * fs); if (i0 + 12 >= len) continue;
        const double eg = X.er * (1 - 0.6 * X.dist), gl = e[1] * std::sqrt ((1 - e[2]) / 2) * 1.41 * eg, gr = e[1] * std::sqrt ((1 + e[2]) / 2) * 1.41 * eg;
        for (int j = 0; j < 8; ++j) { const double w = std::exp (-j * 0.55) * (j ? (rnd.next01() - 0.5) * 1.6 : 1); L[i0 + (size_t) j] += (float) (gl * w * P.erW * 0.6); R[i0 + (size_t) std::lround (j * 1.3)] += (float) (gr * w * P.erW * 0.6); }
    }
    double e2 = 0, pL = 0, pR = 0, hL = 0, hR = 0; const double hp = std::exp (-2 * kPi * 35 / fs);
    for (size_t i = 0; i < len; ++i) { const double xl = L[i], xr = R[i]; hL = hp * (hL + xl - pL); pL = xl; hR = hp * (hR + xr - pR); pR = xr; L[i] = (float) hL; R[i] = (float) hR; e2 += hL * hL + hR * hR; }
    const double nm = std::sqrt (2 / e2); for (size_t i = 0; i < len; ++i) { L[i] *= (float) nm; R[i] *= (float) nm; }
}

// IR combinada (Room + Plate + Hall) para un DECAY k (0,25–2,5) y los controles avanzados
inline void tsImpulse (double fs, const TSShape& X, std::vector<float>& L, std::vector<float>& R)
{
    const auto& S = tsSpaces(); std::vector<float> a[3], b[3]; size_t len = 0;
    const uint32_t seeds[3] = { 101, 202, 303 };
    size_t off[3] = { 0, 0, 0 };
    for (int s = 0; s < 3; ++s) { if (X.w[s] <= 0) continue; TSShape Y = X; Y.size = X.size * X.sz[s]; tsComponent (fs, S[(size_t) s], X.k * X.dk[s], seeds[s], a[s], b[s], Y);
                                  off[s] = (size_t) std::lround (std::max (0.0, X.pre[s]) * fs); len = std::max (len, a[s].size() + off[s]); }
    if (len == 0) { L.assign (64, 0.f); R.assign (64, 0.f); return; }   // las tres a 0 %: reverb muda
    L.assign (len, 0.f); R.assign (len, 0.f);
    for (int s = 0; s < 3; ++s) { if (a[s].empty()) continue; const float w = (float) std::sqrt (S[(size_t) s].w * X.w[s]); const size_t o = off[s]; for (size_t i = 0; i < a[s].size(); ++i) { L[i + o] += a[s][i] * w; R[i + o] += b[s][i] * w; } }
    double e = 0; for (size_t i = 0; i < len; ++i) e += (double) L[i] * L[i] + (double) R[i] * R[i];
    const float nm = (float) std::sqrt (2 / e); for (size_t i = 0; i < len; ++i) { L[i] *= nm; R[i] *= nm; }
}
inline void tsImpulse (double fs, double k, std::vector<float>& L, std::vector<float>& R) { TSShape X; X.k = k; tsImpulse (fs, X, L, R); }

// Cadena de la señal húmeda (pre-delay + EQ interna + TONE). La convolución la hace el host (JUCE) con la IR de tsImpulse.
class TripleSpaceWetEQ
{
public:
    void prepare (double sampleRate, int maxDelaySamples)
    {
        fs = sampleRate; dl.assign ((size_t) maxDelaySamples + 4, 0.f); w = 0; sm.setTime (0.06, fs); gs.setTime (0.015, fs);
        hp1.c = makeBiquad (BqType::HighPass, 170, fs, 0.55, 0); hp2.c = makeBiquad (BqType::HighPass, 110, fs, 0.7, 0);
        dsHp.c = makeBiquad (BqType::HighPass, 4800, fs, 0.7071, 0); dsHp2.c = dsHp.c; dsLp.c = makeBiquad (BqType::LowPass, 4000, fs, 0.7071, 0); dsAtt = onePoleCoef (0.0008, fs); dsRel = onePoleCoef (0.07, fs); dsEnvS = dsEnvB = 0; dsG = 1; dsGA = onePoleCoef (0.001, fs); dsGR = onePoleCoef (0.02, fs);
        mud.c = makeBiquad (BqType::Peaking, 380, fs, 0.8, -2.5); harsh.c = makeBiquad (BqType::Peaking, 3200, fs, 1.1, -1.5); setTone (0); sm.v = 0.1f * (float) fs; { const auto b = eqB; eqB = {}; setEq (b); }
    }
    void setPreDelayMs (float ms) { preT = clampf (ms, 0, 250) / 1000.f * (float) fs; }
    void setTone (float t)                       // −100 (cálido) … +100 (brillante)
    {
        t = clampf (t / 100.f, -1, 1); if (t == lastTone) return; lastTone = t;
        ls.c = makeBiquad (BqType::LowShelf, 300, fs, 0.7071, t > 0 ? -2.5 * t : 2 * -t);
        hs.c = makeBiquad (BqType::HighShelf, 3500, fs, 0.7071, t > 0 ? 6 * t : 10 * t);
        lp.c = makeBiquad (BqType::LowPass, t < 0 ? 18000 * std::pow (4500.0 / 18000, -t) : 18000, fs, 0.5, 0);
    }
    // entrada estéreo → envío mono filtrado (lo que entra a la convolución)
    inline float process (float l, float r)
    {
        const float m = 0.5f * (l + r); const int N = (int) dl.size(); dl[(size_t) w] = m;
        const float d = sm.next (preT), rp = (float) w - d; int i0 = (int) std::floor (rp); const float fr = rp - (float) i0;
        auto at = [&] (int i) { i %= N; if (i < 0) i += N; return dl[(size_t) i]; };
        float x = at (i0) + (at (i0 + 1) - at (i0)) * fr; w = (w + 1) % N;
        x = deEss (x);
        x = hp1.process (x); x = hp2.process (x); x = mud.process (x); x = harsh.process (x); x = ls.process (x); x = hs.process (x); x = lp.process (x);
        if (lcF > 20.5f) x = ulc.process (x);
        if (hcF < 19900.f) x = ulp.process (x);
        for (int k = 0; k < nEq; ++k) x = eqF[(size_t) eqAct[k]].process (x);
        return x;
    }
    // EQ de la reverb: 4 bandas paramétricas sobre el envío (es lineal: igual que ecualizar la reverb, y en mono cuesta menos)
    struct EqBand { bool on = false; int type = 0; float f = 1000, g = 0, q = 1; bool operator!= (const EqBand& o) const { return on != o.on || type != o.type || f != o.f || g != o.g || q != o.q; } };
    void setEq (const std::array<EqBand, 4>& b)
    {
        nEq = 0;
        for (size_t k = 0; k < 4; ++k)
        {
            if (b[k] != eqB[k] && b[k].on) { eqF[k].c = bandCoefs (b[k].type, std::min ((double) b[k].f, fs * 0.45), b[k].type == 3 ? -30.0 : b[k].g, b[k].q, fs); if (! eqB[k].on) eqF[k].reset(); }
            eqB[k] = b[k]; if (b[k].on) eqAct[nEq++] = (int) k;
        }
    }
    static BiquadCoefs bandCoefs (int type, double f, double g, double q, double fs)
    {
        switch (type) { case 1: return makeBiquad (BqType::LowShelf, f, fs, 0.7071, g); case 2: return makeBiquad (BqType::HighShelf, f, fs, 0.7071, g); default: return makeBiquad (BqType::Peaking, f, fs, q, g); }
    }
    // LOW CUT / HIGH CUT del usuario (solo sobre la reverb; en los extremos no actúan)
    void setCuts (float lcHz, float hcHz)
    {
        if (lcHz != lcF) { lcF = lcHz; ulc.c = makeBiquad (BqType::HighPass, juce_max (20.f, lcF), fs, 0.7071, 0); }
        if (hcHz != hcF) { hcF = hcHz; ulp.c = makeBiquad (BqType::LowPass, std::min ((double) hcF, fs * 0.45), fs, 0.7071, 0); }
    }
    // DE-ESSER automático del envío: las "s" no alimentan la reverb (la señal seca no pasa por aquí).
    // Banda sibilante (>4,8 kHz) frente a la señal completa: si la banda domina, se atenúa solo esa banda (máx. −14 dB).
    inline float deEss (float x)
    {
        const float hi = dsHp2.process (dsHp.process (x)), split = x - dsLp.process (x);   // hi: detector · split: banda que se atenúa
        const float aS = std::abs (hi), aB = std::abs (x);
        dsEnvS += (aS - dsEnvS) * (aS > dsEnvS ? dsAtt : dsRel); dsEnvB += (aB - dsEnvB) * (aB > dsEnvB ? dsAtt : dsRel);
        float tg = 1.f; if (dsEnvS > 1e-5f) { const float lim = 0.32f * dsEnvB + 2e-4f; if (dsEnvS > lim) tg = std::max (0.2f, lim / dsEnvS); }
        dsG += (tg - dsG) * (tg < dsG ? dsGA : dsGR);
        return x - split * (1.f - dsG);
    }
    float deEssGain() const { return dsG; }
    static float wetGain (float amountPct) { const float a = clampf (amountPct / 100.f, 0, 1); return 0.52f * std::pow (a, 1.6f); }
private:
    double fs = 48000; std::vector<float> dl; int w = 0; float preT = 0, lastTone = 99; Smooth sm, gs;
    std::array<EqBand, 4> eqB {}; std::array<Biquad, 4> eqF; int eqAct[4] {}, nEq = 0;
    Biquad hp1, hp2, mud, harsh, ls, hs, lp, ulc, ulp, dsHp, dsHp2, dsLp; float lcF = 20, hcF = 20000, dsAtt = 0.02f, dsRel = 0.0003f, dsEnvS = 0, dsEnvB = 0, dsG = 1, dsGA = 0.02f, dsGR = 0.001f;
    static float juce_max (float a, float b) { return a > b ? a : b; }
};

// DUCK: mientras la voz suena, la reverb (solo la señal húmeda) baja; al callar vuelve suave según RELEASE.
class TripleSpaceDucker
{
public:
    void prepare (double sampleRate) { fs = sampleRate; att = onePoleCoef (0.006, fs); envR = onePoleCoef (0.04, fs); env = 0; g = 1; setRelease (400); }
    void setRelease (float ms) { if (ms != relMs) { relMs = ms; rel = onePoleCoef (clampf (ms, 20, 3000) / 1000.0, fs); } }
    void setAmount (float pct) { depthDb = clampf (pct, 0, 100) * 0.2f; }   // 100 % → hasta −20 dB
    // x: nivel de la señal seca (|L|+|R|)/2; devuelve la ganancia para la señal húmeda
    inline float next (float x)
    {
        env += (x - env) * (x > env ? att : envR);        // detector de nivel (pico suavizado)
        const float db = (float) gainToDb (env + 1e-9f), amt = clampf ((db + 48.f) / 24.f, 0, 1);   // −48 dBFS: empieza · −24 dBFS: profundidad total
        const float tg = depthDb <= 0 ? 1.f : (float) dbToGain (-depthDb * amt);
        g += (tg - g) * (tg < g ? att : rel);                                           // baja rápido, se recupera con RELEASE
        return g;
    }
    float gain() const { return g; }
private:
    double fs = 48000; float att = 0.003f, envR = 0.0005f, rel = 0.0001f, relMs = -1, env = 0, g = 1, depthDb = 0;
};

} // namespace dn
