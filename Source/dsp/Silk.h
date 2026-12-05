// SILK — de-esser.
//  · Modo DINÁMICO: de-esser de una perilla (DE-ESS + FOCUS). Detecta la S como «mucho agudo y poco cuerpo» y baja solo lo que hay
//    por encima de FOCUS: y = x − (1−g)·HP(x). Las vocales (con cuerpo) no se tocan: sin bajones de volumen. Sin latencia.
//  · Modo MUTE: detecta cada «S» (energía alta ≫ energía baja) y la silencia por completo; MIX devuelve la cantidad de S que se quiera.
#pragma once
#include "Common.h"

namespace dn {

class Silk
{
public:
    void prepare (double sampleRate)
    {
        for (auto* b : { &mIn[0], &mIn[1], &mOut[0], &mOut[1] }) { b->c = makeBiquad (BqType::HighPass, 3500, sampleRate, 0.7071, 0); b->reset(); } eIn = eOut = 0; mK = (float) onePoleCoef (0.005, sampleRate);
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        eA = k (0.0004); eR = k (0.012); gA = k (0.0006); gR = k (0.028); sm = k (0.02); hpA = (float) std::exp (-2 * kPi * 150 / fs);
        mA = k (0.0002); mR = k (0.006); gOpen = k (0.0008); gClose = k (0.02); holdN = (int) (0.012 * fs);
        dl[0].c = dl[1].c = makeBiquad (BqType::LowPass, 1500, fs, 0.707, 0);   // cuerpo de la voz
        { const Adv a = adv; adv = Adv(); setAdvanced (a); }
        reset();
    }
    void reset() { for (auto& c : st) for (auto& h : c) h = {}; for (auto& b : dh) b.reset(); for (auto& b : dl) b.reset(); for (auto& b : mh) b.reset(); for (auto& b : ml) b.reset(); bE = fE = hx = hy = 0; gr = 0; am = 0; li = 0; fCur = -1; hE = lE = 0; gate = 0; hold = 0; mf = -1; mode = mTarget; }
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

    // ---- modo DINÁMICO (estilo de-esser de una perilla): compara lo que hay por encima de FOCUS con el CUERPO de la voz (< 1,5 kHz).
    //  Una vocal tiene mucho cuerpo → no se toca. Una S casi no tiene cuerpo → se baja SOLO la parte de arriba de FOCUS.
    //  DE-ESS sube la sensibilidad y la profundidad a la vez. Sin latencia. 0 % = intacta.
    // ---- medición REAL de cuánto baja la S: agudos (> 3,5 kHz) que entran contra agudos que salen, en tramos de 5 ms.
    //      Sirve igual en los dos modos (en MUTE con MIX 50 % marca 6,0 dB). getRealGR() = máximo del bloque.
    float getRealGR() const { return realM; }
    void process (float* L, float* R, int n)
    {
        realM = 0;
        for (int o = 0; o < n; o += kChunk)
        {
            const int m = std::min (kChunk, n - o);
            for (int i = 0; i < m; ++i) inMid[i] = R ? 0.5f * (L[o + i] + R[o + i]) : L[o + i];
            processCore (L + o, R ? R + o : nullptr, m);
            for (int i = 0; i < m; ++i)
            {
                const float hi = mIn[1].process (mIn[0].process (inMid[i])), outM = R ? 0.5f * (L[o + i] + R[o + i]) : L[o + i], ho = mOut[1].process (mOut[0].process (outM));
                eIn += (hi * hi - eIn) * mK; eOut += (ho * ho - eOut) * mK;
                if (eIn > 1e-7f && li < 1e-4f) realM = std::max (realM, clampf (10 * std::log10 (eIn / std::max (eOut, 1e-14f)), 0, 40));
            }
        }
    }
private:
    static constexpr int kChunk = 256; float inMid[kChunk] {}; Biquad mIn[2], mOut[2]; float eIn = 0, eOut = 0, mK = 0.1f, realM = 0;
public:
    void processCore (float* L, float* R, int n)
    {
        if (mTarget != mode) { mode = mTarget; gr = 0; gate = 0; am = 0; }
        if (mode == 1) { processMute (L, R, n); return; }
        gateM = 0;
        const float tA = on ? target : 0.f, tL = (on && listen) ? 1.f : 0.f; grM = 0;
        if (tA <= 0 && am < 1e-4f && tL <= 0 && li < 1e-4f && gr < 1e-3f) { am = li = 0; return; }   // 0 %: intacta
        const float fN = fCur < 0 ? fTarget : std::exp (std::log (fCur) + (std::log (fTarget) - std::log (fCur)) * 0.25f);
        if (std::fabs (fN - fCur) > 0.01f)
        {
            const double fc = clampf (fN * 0.6f / std::sqrt (std::max (0.25f, adv.bw)), 1500, 15000);   // BANDWIDTH ensancha hacia abajo
            hpK = (float) std::exp (-2 * kPi * fc / fs);                                          // repisa de 1.er orden ×2 (y = LP + g·HP: con g = 1 es exactamente la señal)
            dh[0].c = dh[1].c = makeBiquad (BqType::HighPass, fN * 0.75, fs, 0.707, 0); fCur = fN;
        }
        const float aB = am + (tA - am) * 0.5f, sA = std::pow (aB, 0.8f);
        const float thr = 8 - 16 * sA + adv.thr, ratio = 2 + 6 * aB, cap = aB > 0 ? (adv.range < 0 ? 4 + 16 * aB : adv.range) : 0, knee = 6, sl = 1 - 1 / ratio;
        for (int i = 0; i < n; ++i)
        {
            am += (tA - am) * sm; li += (tL - li) * sm;
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr);
            const float hi = std::fabs (dh[1].process (dh[0].process (m))), lo = std::fabs (dl[1].process (dl[0].process (m)));
            bE += (hi - bE) * (hi > bE ? eA : eR); fE += (lo - fE) * (lo > fE ? eA : eR);
            float tgt = 0;
            if (bE > 3e-4f) { const float r = 20 * std::log10 ((bE + 1e-9f) / (fE + 1e-5f)), ov = r - thr; tgt = ov <= -knee / 2 ? 0 : ov < knee / 2 ? sl * (ov + knee / 2) * (ov + knee / 2) / (2 * knee) : sl * ov; if (tgt > cap) tgt = cap; }
            gr += (tgt - gr) * (tgt > gr ? gA : gR); grM = std::max (grM, gr);
            const float g = std::pow (10.f, -gr / 20);
            const float k2 = 1 - std::sqrt (g);                                                    // cada repisa hace la mitad (en dB)
            auto shelf = [&] (float x, int c) { float h1 = hp1 (st[c][0], x), y = x - k2 * h1, h2 = hp1 (st[c][1], y); return std::pair<float, float> (y - k2 * h2, h1); };
            const auto [sl_, pl] = shelf (xl, 0); const auto [sr_, pr] = R ? shelf (xr, 1) : std::pair<float, float> (sl_, pl);
            const float yl = adv.wide ? xl * g : sl_, yr = adv.wide ? xr * g : sr_;                 // banda completa (avanzado): baja toda la señal en la S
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
    std::array<Biquad, 2> dh, dl; float hpK = 0.5f; struct HP1 { float x1 = 0, y1 = 0; } st[2][2];
    float hp1 (HP1& h, float x) const { const float y = hpK * (h.y1 + x - h.x1); h.x1 = x; h.y1 = y; return y; }
};

} // namespace dn
