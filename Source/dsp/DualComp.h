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
        reset();
    }
    void reset() { am = 0; fEnv = 0; oMs = 0; of = 0; os = 0; mem = 0; mk = 0; dcL = dcR = 0; inS = 0; ref = -90; warm = 0; age = 0; lIn = lPre = 1e-9; grF = grO = 0; }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setOn (bool o) { on = o; }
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
            if (sDb > -55) { if (warm < 12000) { ++warm; if (sDb > ref) ref = sDb; } else ref += (sDb - ref) * (sDb > ref ? rUp : rDn); }
            // etapa 1: FET 1176 (4:1, realimentado)
            const float fThr = ref + fOff, fW = 2, lf = 20 * std::log10 (fEnv + 1e-9f), ovF = lf - fThr;
            float gF = ovF <= -fW / 2 ? 0 : ovF < fW / 2 ? 3 * (ovF + fW / 2) * (ovF + fW / 2) / (2 * fW) : 3 * ovF; if (gF > 30) gF = 30;
            const float gainF = std::pow (10.f, -gF / 20);
            float xL = iL * gainF, xR = iR * gainF;
            const float cF = cF0 + 0.002f * gF; xL += cF * xL * xL; xR += cF * xR * xR;            // armónicos pares del FET
            const float pkF = std::max (std::fabs (xL), std::fabs (xR)); fEnv += (pkF - fEnv) * (pkF > fEnv ? fA : fR);
            // etapa 2: OPTO LA-2A (realimentado)
            const float oThr = ref + oOff, oW = 12, lo = 10 * std::log10 (oMs + 1e-12f), ovO = lo - oThr;
            const float tgO = ovO <= -oW / 2 ? 0 : ovO < oW / 2 ? (oRt - 1) * (ovO + oW / 2) * (ovO + oW / 2) / (2 * oW) : (oRt - 1) * ovO;
            of += (tgO - of) * (tgO > of ? oA : oRf);
            os += (tgO - os) * (tgO > os ? oA * 0.5f : relS);
            { const float mt = tgO > 1 ? std::min (1.f, tgO / 6) : 0.f; mem += (mt - mem) * (mt > mem ? memK : memD); }
            float gO = 0.6f * of + 0.4f * os; if (gO > 30) gO = 30;
            const float gainO = std::pow (10.f, -gO / 20); xL *= gainO; xR *= gainO;
            oMs += (std::max (xL * xL, xR * xR) - oMs) * oDet;
            const float g = std::pow (10.f, mk / 20); xL *= g; xR *= g;
            xL -= d3 * xL * xL * xL; xR -= d3 * xR * xR * xR;                                       // válvula de salida
            if (sDb > -60) { lIn += (e2 - lIn) * lK; lPre += (std::max (xL * xL, xR * xR) - lPre) * lK; mk += 10 * std::log10 (lIn / lPre) * (age < 96000 ? mkK * 4 : mkK); ++age; mk = clampf (mk, 0, 18); }
            dcL += (xL - dcL) * dcK; dcR += (xR - dcR) * dcK; xL -= dcL; xR -= dcR;
            const float w = am < 0.02f ? am / 0.02f : 1.f;
            L[i] = w < 1 ? iL + (softCeiling (xL) - iL) * w : softCeiling (xL);
            if (R) R[i] = w < 1 ? iR + (softCeiling (xR) - iR) * w : softCeiling (xR);
            grFm = std::max (grFm, gF); grOm = std::max (grOm, gO);
        }
    }

private:
    double fs = 48000; float target = 0.5f; bool on = true;
    float fA, fR, oDet, oA, oRf, memK, memD, amK, mkK, sK, rUp, rDn, lK, dcK;
    float am, fEnv, oMs, of, os, mem, mk, dcL, dcR, inS, ref, lIn, lPre, grF, grO, grFm = 0, grOm = 0; int warm, age;
};

} // namespace dn
