// DUAL COMP — 1176 (FET, realimentado, 4:1) → LA-2A (óptico T4, liberación en dos etapas con memoria)
#pragma once
#include "Common.h"

namespace dn {

class DualComp
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        fA = k (0.0012); fR = k (1.0); oDet = k (0.004); oA = k (0.025); oRf = k (0.060); memK = k (3); memD = k (6);
        amK = k (0.020); mkK = k (1.5); sK = k (0.05); rUp = k (0.15); rDn = k (8); lK = k (1.5); dcK = k (1.0 / (2 * kPi * 6));
        { const Adv a = adv; adv = Adv(); setAdvanced (a); }   // recalcula los coeficientes avanzados a la nueva frecuencia de muestreo
        reset();
    }
    void reset() { scL.reset(); scR.reset(); scL2.reset(); scR2.reset(); empZ = 0; am = 0; fEnv = 0; oMs = 0; of = 0; os = 0; mem = 0; mk = 0; gCur = gTgt; dcL = dcR = 0; inS = 0; ref = kRef; warm = 0; age = 0; lIn = lPre = 1e-9; grF = grO = 0; }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setOn (bool o) { on = o; }
    // AVANZADO. Con los valores por defecto el sonido es exactamente el de siempre (mismos coeficientes).
    struct Adv { bool fetOn = true; float fetIn = 0; int ratio = 0; float atkMs = 1.2f, relMs = 1000; bool optoOn = true; float peak = 0; bool limit = false; float emph = 0, scHp = 20; bool makeup = false; float gain = 0; };   // makeup: retirado (se ignora) · gain: GAIN manual del OPTO en dB
    void setAdvanced (const Adv& a)
    {
        gTgt = (float) dbToGain (clampf (a.gain, -6, 24));
        if (a.atkMs != adv.atkMs) fA = std::abs (a.atkMs - 1.2f) < 1e-3f ? onePoleCoef (0.0012, fs) : onePoleCoef (clampf (a.atkMs, 0.02f, 5) / 1000.0, fs);
        if (a.relMs != adv.relMs) fR = std::abs (a.relMs - 1000.f) < 0.05f ? onePoleCoef (1.0, fs) : onePoleCoef (clampf (a.relMs, 20, 3000) / 1000.0, fs);
        if (a.scHp != adv.scHp && a.scHp > 20.5f) scL.c = scR.c = scL2.c = scR2.c = makeBiquad (BqType::HighPass, a.scHp, fs, 0.7071, 0);
        if (a.emph != adv.emph) empA = (float) std::exp (-2 * kPi * 2500 / fs);
        adv = a;
    }
    float getFetGR() const { return grFm; }   // dB, para los medidores
    float getOptoGR() const { return grOm; }

    void process (float* L, float* R, int n)
    {
        const float tgt = on ? target : 0.f;
        grFm = grOm = 0;
        if (tgt <= 0 && am < 1e-4f) { if (am != 0) reset(); return; }        // 0 %: señal intacta
        const float relS = onePoleCoef (0.3 + 4.7 * mem, fs);
        const float amB = am + (tgt - am) * (1 - std::pow (1 - amK, n / 2.f));
        const float fOff = 10 - 14 * std::pow (amB, 1.1f), oOff = 2 - 14 * std::pow (amB, 1.4f), oRt = 2 + 2 * amB, d3 = 0.035f * amB, cF0 = 0.02f * amB;
        for (int i = 0; i < n; ++i)
        {
            am += (tgt - am) * amK;
            const float iL = L[i], iR = R ? R[i] : iL, e2 = std::max (iL * iL, iR * iR);
            inS += (e2 - inS) * sK; const float sDb = 10 * std::log10 (inS + 1e-12f);
            (void) sDb;   // umbral FIJO (como un 1176 / LA-2A de verdad): ya no se adapta al volumen de la voz, así no hay cambios de volumen solos
            // etapa 1: FET 1176 (4:1, realimentado)
            const float fThr = ref + fOff - adv.fetIn, fW = adv.ratio == 4 ? 6.f : 2.f, lf = 20 * std::log10 (fEnv + 1e-9f), ovF = lf - fThr, rs = kRs[adv.ratio];
            float gF = ovF <= -fW / 2 ? 0 : ovF < fW / 2 ? rs * (ovF + fW / 2) * (ovF + fW / 2) / (2 * fW) : rs * ovF; if (gF > 30) gF = 30;
            if (! adv.fetOn) gF = 0;
            const float gainF = std::pow (10.f, -gF / 20);
            float xL = iL * gainF, xR = iR * gainF;
            if (adv.fetOn) { const float cF = (cF0 + 0.002f * gF) * (adv.ratio == 4 ? 1.8f : 1.f); xL += cF * xL * xL; xR += cF * xR * xR; }   // armónicos pares del FET («ALL»: más sucio)
            float pkF; if (adv.scHp > 20.5f) { const float hl = scL.process (xL), hr = scR.process (xR); pkF = std::max (std::fabs (hl), std::fabs (hr)); } else pkF = std::max (std::fabs (xL), std::fabs (xR));
            fEnv += (pkF - fEnv) * (pkF > fEnv ? fA : fR);
            // etapa 2: OPTO LA-2A (realimentado)
            const float oThr = ref + oOff - adv.peak, oW = 12, lo = 10 * std::log10 (oMs + 1e-12f), ovO = lo - oThr, oR = adv.limit ? oRt * 4 : oRt;
            float tgO = ovO <= -oW / 2 ? 0 : ovO < oW / 2 ? (oR - 1) * (ovO + oW / 2) * (ovO + oW / 2) / (2 * oW) : (oR - 1) * ovO; if (! adv.optoOn) tgO = 0;
            of += (tgO - of) * (tgO > of ? oA : oRf);
            os += (tgO - os) * (tgO > os ? oA * 0.5f : relS);
            { const float mt = tgO > 1 ? std::min (1.f, tgO / 6) : 0.f; mem += (mt - mem) * (mt > mem ? memK : memD); }
            float gO = 0.6f * of + 0.4f * os; if (gO > 30) gO = 30;
            const float gainO = std::pow (10.f, -gO / 20); xL *= gainO; xR *= gainO;
            { float dl = xL, dr = xR;
              if (adv.scHp > 20.5f) { dl = scL2.process (dl); dr = scR2.process (dr); }
              if (adv.emph > 0) { const float m = 0.5f * (dl + dr); empZ = empA * empZ + (1 - empA) * m; const float hi = (m - empZ) * adv.emph * 0.04f; dl += hi; dr += hi; }   // EMPHASIS: los agudos comprimen más
              oMs += (std::max (dl * dl, dr * dr) - oMs) * oDet; }
            gCur += (gTgt - gCur) * sK; xL *= gCur; xR *= gCur;                                   // GAIN manual (fijo: nunca se mueve solo)
            xL -= d3 * xL * xL * xL; xR -= d3 * xR * xR * xR;                                       // válvula de salida
            dcL += (xL - dcL) * dcK; dcR += (xR - dcR) * dcK; xL -= dcL; xR -= dcR;
            const float w = am < 0.02f ? am / 0.02f : 1.f;
            L[i] = w < 1 ? iL + (softCeiling (xL) - iL) * w : softCeiling (xL);
            if (R) R[i] = w < 1 ? iR + (softCeiling (xR) - iR) * w : softCeiling (xR);
            grFm = std::max (grFm, gF); grOm = std::max (grOm, gO);
        }
    }

private:
    static constexpr float kRs[5] = { 3, 7, 11, 19, 19 };   // pendiente (ratio − 1): 4:1 · 8:1 · 12:1 · 20:1 · ALL
    Adv adv; Biquad scL, scR, scL2, scR2; float empA = 0.7f, empZ = 0;
    double fs = 48000; float target = 0.5f; bool on = true;
    float fA, fR, oDet, oA, oRf, memK, memD, amK, mkK, sK, rUp, rDn, lK, dcK;
    static constexpr float kRef = -16.f;   // nivel de referencia fijo (dBFS, potencia de pico en 50 ms) para MIX / INPUT / PEAK REDUCTION
    float am, fEnv, oMs, of, os, mem, mk, dcL, dcR, inS, ref, lIn, lPre, grF, grO, grFm = 0, grOm = 0, gCur = 1, gTgt = 1; int warm, age;
};

} // namespace dn
