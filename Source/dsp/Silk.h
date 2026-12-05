// SILK — de-esser.
//  · Modo DINÁMICO: ecualización dinámica  y = x − (1−g)·BP(x). Sin latencia, solo actúa cuando hay sibilancia.
//  · Modo MUTE: detecta cada «S» (energía alta ≫ energía baja) y la silencia por completo; MIX devuelve la cantidad de S que se quiera.
#pragma once
#include "Common.h"

namespace dn {

class Silk
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        eA = k (0.0004); eR = k (0.012); gA = k (0.0006); gR = k (0.028); sm = k (0.02); hpA = (float) std::exp (-2 * kPi * 150 / fs);
        mA = k (0.0002); mR = k (0.006); gOpen = k (0.0008); gClose = k (0.02); holdN = (int) (0.012 * fs);
        { const Adv a = adv; adv = Adv(); setAdvanced (a); }
        reset();
    }
    void reset() { for (auto& b : ap) b.reset(); det.reset(); for (auto& b : mh) b.reset(); for (auto& b : ml) b.reset(); bE = fE = hx = hy = 0; gr = 0; am = 0; li = 0; fCur = -1; hE = lE = 0; gate = 0; hold = 0; mf = -1; mode = mTarget; }
    void setMode (int m) { mTarget = m ? 1 : 0; }       // 0 dinámico · 1 mute
    void setMix (float pct) { mix = clampf (pct / 100.f, 0, 1); }
    float getGate() const { return gateM; }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setFreq (float hz) { fTarget = clampf (hz, 2000, 12000); }
    void setListen (bool l) { listen = l; }           // audición exclusiva de la banda
    void setOn (bool o) { on = o; }
    // AVANZADO (por defecto = sonido de siempre): THRESHOLD desplaza el umbral · RANGE máx. (−1 = automático) · ancho de banda · tiempos · banda completa · HOLD (modo MUTE)
    struct Adv { float thr = 0, range = -1, bw = 1, atkMs = 0.6f, relMs = 28, holdMs = 12; bool wide = false; };
    void setAdvanced (const Adv& a)
    {
        if (a.atkMs != adv.atkMs) gA = std::abs (a.atkMs - 0.6f) < 1e-3f ? onePoleCoef (0.0006, fs) : onePoleCoef (clampf (a.atkMs, 0.05f, 10) / 1000.0, fs);
        if (a.relMs != adv.relMs) gR = std::abs (a.relMs - 28.f) < 0.01f ? onePoleCoef (0.028, fs) : onePoleCoef (clampf (a.relMs, 2, 500) / 1000.0, fs);
        if (a.holdMs != adv.holdMs) holdN = std::abs (a.holdMs - 12.f) < 0.01f ? (int) (0.012 * fs) : (int) (clampf (a.holdMs, 1, 100) / 1000.0 * fs);
        if (a.bw != adv.bw) fCur = -1;   // recalcula los filtros con el nuevo ancho
        adv = a;
    }
    Adv adv;
    float getGR() const { return grM; }
    static double qFor (double f) { return 2.2 - 1.2 * std::log (f / 2000) / std::log (6.0); }   // ancho de banda automático

    void process (float* L, float* R, int n)
    {
        if (mTarget != mode) { mode = mTarget; gr = 0; gate = 0; am = 0; }
        if (mode == 1) { processMute (L, R, n); return; }
        gateM = 0;
        const float tA = on ? target : 0.f, tL = (on && listen) ? 1.f : 0.f; grM = 0;
        if (tA <= 0 && am < 1e-4f && tL <= 0 && li < 1e-4f && gr < 1e-3f) { am = li = 0; return; }   // 0 %: intacta
        const float fN = fCur < 0 ? fTarget : std::exp (std::log (fCur) + (std::log (fTarget) - std::log (fCur)) * 0.25f);
        if (std::fabs (fN - fCur) > 0.01f) { const double q = std::abs (adv.bw - 1.f) < 1e-4f ? qFor (fN) : qFor (fN) / adv.bw; const auto c = makeBiquad (BqType::BandPass, fN, fs, q, 0); ap[0].c = ap[1].c = c; det.c = makeBiquad (BqType::BandPass, fN, fs, q * 1.35, 0); fCur = fN; }
        const float aB = am + (tA - am) * 0.5f, thr = -5 - 13 * std::pow (aB, 0.8f) + adv.thr, ratio = 2 + 4 * aB, cap = aB > 0 ? (adv.range < 0 ? 3 + 9 * aB : adv.range) : 0, knee = 6, sl = 1 - 1 / ratio;
        for (int i = 0; i < n; ++i)
        {
            am += (tA - am) * sm; li += (tL - li) * sm;
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr);
            const float v = det.process (m); hy = hpA * (hy + m - hx); hx = m;
            const float ab = std::fabs (v), af = std::fabs (hy);
            bE += (ab - bE) * (ab > bE ? eA : eR); fE += (af - fE) * (af > fE ? eA : eR);
            float tgt = 0;
            if (bE > 3e-4f) { const float r = 20 * std::log10 (bE / (fE + 1e-9f)), ov = r - thr; tgt = ov <= -knee / 2 ? 0 : ov < knee / 2 ? sl * (ov + knee / 2) * (ov + knee / 2) / (2 * knee) : sl * ov; if (tgt > cap) tgt = cap; }
            gr += (tgt - gr) * (tgt > gr ? gA : gR); grM = std::max (grM, gr);
            const float g = std::pow (10.f, -gr / 20), k = 1 - g;
            const float pl = ap[0].process (xl), pr = ap[1].process (xr);
            const float yl = adv.wide ? xl * g : xl - k * pl, yr = adv.wide ? xr * g : xr - k * pr;   // banda completa: baja toda la señal en la S
            L[i] = li > 1e-4f ? yl + (pl * 1.4f - yl) * li : yl;
            if (R) R[i] = li > 1e-4f ? yr + (pr * 1.4f - yr) * li : yr;
        }
    }

    // ---- modo MUTE: compuerta de sibilancia de banda completa (sin latencia)
    void processMute (float* L, float* R, int n)
    {
        const float tA = on ? target : 0.f, tL = (on && listen) ? 1.f : 0.f; grM = 0; gateM = 0;
        if (! on && gate < 1e-4f && li < 1e-4f) { gate = li = 0; return; }
        if (std::fabs (fTarget - mf) > 1)
        {
            mf = fTarget; const double hp = std::max (1800.0, fTarget * 0.55);   // «S»: lo que hay por encima de ~0.55·FREQ
            mh[0].c = mh[1].c = makeBiquad (BqType::HighPass, hp, fs, 0.707, 0); ml[0].c = ml[1].c = makeBiquad (BqType::LowPass, 1200, fs, 0.707, 0);
        }
        // SENSIBILIDAD (AMOUNT): umbral de la relación alta/baja, de +12 dB (solo S muy claras) a −6 dB (todo lo sibilante)
        const float thr = 12 - 18 * tA + adv.thr, depth = tA > 0 ? 1.f : 0.f;
        for (int i = 0; i < n; ++i)
        {
            li += (tL - li) * sm;
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr);
            const float h = std::fabs (mh[1].process (mh[0].process (m))), l = std::fabs (ml[1].process (ml[0].process (m)));
            hE += (h - hE) * (h > hE ? mA : mR); lE += (l - lE) * (l > lE ? mA : mR);
            bool s = false; if (hE > 1e-3f) s = 20 * std::log10 ((hE + 1e-9f) / (lE + 1e-6f)) > thr;
            if (s) hold = holdN; else if (hold > 0) --hold;
            const float tg = (hold > 0 ? 1.f : 0.f) * depth;
            gate += (tg - gate) * (tg > gate ? gOpen : gClose); gateM = std::max (gateM, gate);
            const float g = 1 - gate * (1 - mix);                         // en la S: queda solo MIX
            grM = std::max (grM, std::min (40.f, -20 * std::log10 (std::max (g, 1e-2f))));
            const float yl = xl * g, yr = xr * g;
            L[i] = li > 1e-4f ? yl + (xl * gate - yl) * li : yl;          // LISTEN: solo las S que se quitan
            if (R) R[i] = li > 1e-4f ? yr + (xr * gate - yr) * li : yr;
        }
    }

private:
    int mode = 0, mTarget = 0, hold = 0, holdN = 576; float mix = 0, hE = 0, lE = 0, gate = 0, gateM = 0, mf = -1, mA = 0, mR = 0, gOpen = 0, gClose = 0;
    std::array<Biquad, 2> mh, ml;
    double fs = 48000; float target = 0.5f, fTarget = 6500, fCur = -1; bool on = true, listen = false;
    float eA, eR, gA, gR, sm, hpA, bE, fE, hx, hy, gr, am, li, grM = 0;
    std::array<Biquad, 2> ap; Biquad det;
};

} // namespace dn
