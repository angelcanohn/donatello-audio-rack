// Pruebas del motor (se compilan sin JUCE): mismas mediciones que en Donatello
#include <complex>
#include <functional>
#include "../Source/dsp/SweetTrick.h"
#include "../Source/dsp/DualComp.h"
#include "../Source/dsp/Silk.h"
#include "../Source/dsp/QuadBlend.h"
#include "../Source/dsp/InputOutput.h"
#include "../Source/dsp/Echology.h"
#include "../Source/dsp/AcDelay3.h"
#include "../Source/dsp/SweetAir.h"
#include "../Source/dsp/TripleSpace.h"
#include "../Source/dsp/Preamp1073.h"
#include "../Source/dsp/Exciter.h"
#include "../Source/dsp/NoiseReduction.h"
#include "../Source/dsp/Smooth.h"
#include "../Source/dsp/Glass.h"
#include "../Source/dsp/Smack.h"
#include "../Source/dsp/SpaceVerb.h"
#include "../Source/dsp/Limiter.h"
#include "../Source/dsp/AnalogDoubler.h"
#include <atomic>
#include "../Source/dsp/PitchFix.h"
#include <cstdio>
#include <random>
using namespace dn;
static int fails = 0;
#define CHECK(c, msg, ...) do { bool ok_ = (c); std::printf ("%s " msg "\n", ok_ ? "OK  " : "FAIL", __VA_ARGS__); if (!ok_) ++fails; } while (0)
static const double FS = 48000;
template <class P> static void runBlocks (P& p, std::vector<float>& L, std::vector<float>& R, int bs = 128) { for (size_t o = 0; o < L.size(); o += (size_t) bs) { int n = (int) std::min ((size_t) bs, L.size() - o); p.process (L.data() + o, R.data() + o, n); } }
static double rmsDb (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return 10 * std::log10 (s / (double) (b - a) + 1e-30); }

int main()
{
    std::mt19937 rng (1); std::uniform_real_distribution<float> U (-1, 1);
    auto noise = [&] (size_t n, float g) { std::vector<float> v (n); for (auto& x : v) x = U (rng) * g; return v; };

    // ---------- SWEET TRICK
    {
        const double r50 = SweetTrick::responseDb (1, 50, FS), r300 = SweetTrick::responseDb (1, 300, FS), r9k = SweetTrick::responseDb (1, 9000, FS), r20k = SweetTrick::responseDb (1, 20000, FS);
        CHECK (std::fabs (r50 - 8.1) < 0.5 && std::fabs (r300 + 2.6) < 0.5 && std::fabs (r9k - 5.7) < 0.6 && r20k < -2.5, "SweetTrick curvas 100%%: 50Hz %+.1f 300Hz %+.1f 9k %+.1f 20k %+.1f dB", r50, r300, r9k, r20k);
        CHECK (std::fabs (SweetTrick::responseDb (0, 1000, FS)) < 1e-9, "SweetTrick 0%% plano (%g dB)", SweetTrick::responseDb (0, 1000, FS));
        SweetTrick s; s.prepare (FS); s.setAmount (0); auto L = noise (48000, .5f), R = L, L0 = L; runBlocks (s, L, R);
        double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max (d, (double) std::fabs (L[i] - L0[i])); CHECK (d == 0, "SweetTrick 0%% intacto (dif %g)", d);
    }
    // ---------- DUAL COMP
    {
        const size_t T = (size_t) FS * 10; std::vector<float> x (T); std::mt19937 r2 (3); std::uniform_real_distribution<float> u (-1, 1); float lp = 0;
        for (size_t i = 0; i < T; ++i) { const double t = i / FS, syl = std::pow (std::max (0.0, std::sin (2 * kPi * 3.3 * t)), 2) * (0.4 + 0.6 * std::fabs (std::sin (2 * kPi * .37 * t))); lp += (u (r2) - lp) * .15f; x[i] = (float) ((lp * 1.6 * syl + 0.25 * std::sin (2 * kPi * 180 * t) * syl) * 0.5); }
        for (float a : { 25.f, 50.f, 100.f }) { DualComp c; c.prepare (FS); c.setAmount (a); auto L = x, R = x; runBlocks (c, L, R); const double diff = rmsDb (L, (size_t) FS * 3, T) - rmsDb (x, (size_t) FS * 3, T);
            CHECK (diff < 0 && diff > -20, "DualComp %.0f%%: comprime, sin compensación automática (%+.2f dB)", a, diff); }
        {   // sin AUTO MAKEUP el volumen no se mueve solo: misma frase repetida = mismo nivel al principio y al final
            DualComp c; c.prepare (FS); c.setAmount (50); auto L = x, R = x; runBlocks (c, L, R);
            const size_t P = (size_t) (FS / 3.3 * 10); double worst = 0; const double r0 = rmsDb (L, P, 2 * P) - rmsDb (x, P, 2 * P);
            for (size_t s0 = 2 * P; s0 + P <= T; s0 += P) worst = std::max (worst, std::fabs ((rmsDb (L, s0, s0 + P) - rmsDb (x, s0, s0 + P)) - r0));
            CHECK (worst < 0.5, "DualComp sin saltos de volumen: la ganancia no deriva con el tiempo (máx %.2f dB)", worst);
            DualComp::Adv g6; g6.gain = 6; DualComp c2; c2.prepare (FS); c2.setAdvanced (g6); c2.setAmount (100); DualComp c0; c0.prepare (FS); c0.setAmount (100);
            auto A = x, B = x, A0 = x, B0 = x; runBlocks (c2, A, B); runBlocks (c0, A0, B0); const double gd = rmsDb (A, (size_t) FS * 3, T) - rmsDb (A0, (size_t) FS * 3, T);
            CHECK (std::fabs (gd - 6) < 0.6, "DualComp GAIN +6 dB → %+.2f dB", gd);
        }
        DualComp c; c.prepare (FS); c.setAmount (0); auto L = x, R = x; runBlocks (c, L, R); double d = 0; for (size_t i = 0; i < T; ++i) d = std::max (d, (double) std::fabs (L[i] - x[i])); CHECK (d == 0, "DualComp 0%% intacto (dif %g)", d);
        // techo
        std::vector<float> h (48000 * 2); for (size_t i = 0; i < h.size(); ++i) h[i] = (std::sin (2 * kPi * 100 * i / FS) > 0 ? 1.f : -1.f) * 1.5f; DualComp c2; c2.prepare (FS); c2.setAmount (100); auto H = h, H2 = h; runBlocks (c2, H, H2);
        float mx = 0; for (size_t i = 4800; i < H.size(); ++i) mx = std::max (mx, std::fabs (H[i])); CHECK (mx <= 1.0f, "DualComp sin clipping con +3,5 dBFS (pico %.3f)", mx);
    }
    // ---------- SILK
    {
        const size_t T = (size_t) FS * 6; std::vector<float> x (T); std::vector<int> lab (T); std::mt19937 r3 (5); std::uniform_real_distribution<float> u (-1, 1);
        Biquad sb; sb.c = makeBiquad (BqType::BandPass, 7000, FS, 2.5, 0); Biquad f1, f2; f1.c = makeBiquad (BqType::BandPass, 750, FS, 5, 0); f2.c = makeBiquad (BqType::BandPass, 2900, FS, 8, 0); double ph = 0;
        for (size_t i = 0; i < T; ++i) { const double t = i / FS; const int seg = (int) (t / .25); const double inS = std::fmod (t, .25) / .25, env = std::pow (std::sin (kPi * inS), .6); const bool isS = seg % 3 == 2;
            ph += 215 / FS; ph -= std::floor (ph); const float src = (float) (2 * ph - 1) * .6f; float v = isS ? sb.process (u (r3)) * 1.2f : (f1.process (src) + f2.process (src) * .3f); x[i] = (float) (v * env * .5); lab[i] = isS ? 2 : 1; }
        Silk s; s.prepare (FS); s.setAmount (50); s.setFreq (7200); auto L = x, R = x; Biquad m1, m2; m1.c = m2.c = makeBiquad (BqType::BandPass, 7200, FS, 1.2, 0);
        runBlocks (s, L, R); double es = 0, eo = 0, vs = 0, vo = 0; for (size_t i = 0; i < T; ++i) { const double a = m1.process (x[i]), b = m2.process (L[i]); if (lab[i] == 2) { es += a * a; eo += b * b; } else { vs += a * a; vo += b * b; } }
        const double sib = 10 * std::log10 (eo / es), vow = 10 * std::log10 (vo / vs);
        CHECK (sib < -3 && vow > -0.3, "Silk 50%%: sibilantes %+.1f dB, vocales %+.2f dB", sib, vow);
        {   // voz brillante (formantes + realce de aire +9 dB) con vocales largas: el DINÁMICO no debe bajar el volumen de las vocales; las S sí
            std::mt19937 r4 (3); std::uniform_real_distribution<float> u4 (-1, 1);
            Biquad g1, g2, g3, air, s1, s2; g1.c = makeBiquad (BqType::BandPass, 700, FS, 4, 0); g2.c = makeBiquad (BqType::BandPass, 2600, FS, 6, 0); g3.c = makeBiquad (BqType::BandPass, 3400, FS, 6, 0);
            air.c = makeBiquad (BqType::HighShelf, 5000, FS, 0.7, 9); s1.c = makeBiquad (BqType::HighPass, 4500, FS, 0.7, 0); s2.c = makeBiquad (BqType::LowPass, 11000, FS, 0.7, 0);
            const size_t T3 = (size_t) FS * 6; std::vector<float> y (T3); std::vector<int> lb (T3); double p3 = 0;
            for (size_t i = 0; i < T3; ++i) { const double t = i / FS, sct = std::fmod (t, 1.0); const bool isS = sct > 0.8 && sct < 0.92;
                const double env = isS ? std::sin (kPi * (sct - 0.8) / 0.12) : (sct < 0.75 ? std::min (1.0, std::min (sct / 0.03, (0.75 - sct) / 0.05)) : 0);
                p3 += 200 * (1 + 0.012 * std::sin (2 * kPi * 5 * t)) / FS; p3 -= std::floor (p3); const float src = (float) (2 * p3 - 1);
                const float vv = air.process (g1.process (src) + 0.5f * g2.process (src) + 0.35f * g3.process (src) + 0.08f * src), ss = s2.process (s1.process (u4 (r4))) * 0.35f;
                y[i] = (float) ((isS ? ss : vv) * env * 0.4); lb[i] = isS ? 2 : (env > 0.5 ? 1 : 0); }
            for (float am : { 50.f, 100.f })
            {
                Silk q; q.prepare (FS); q.setAmount (am); q.setFreq (4500); auto A = y, B = y; runBlocks (q, A, B);
                double worst = 0, es = 0, eo = 0;
                for (size_t a0 = 0; a0 + 2400 <= T3; a0 += 2400) { bool allV = true; double e1 = 0, e2 = 0; for (size_t i = a0; i < a0 + 2400; ++i) { allV &= lb[i] == 1; e1 += (double) y[i] * y[i]; e2 += (double) A[i] * A[i]; } if (allV) worst = std::min (worst, 10 * std::log10 (e2 / e1)); }
                for (size_t i = 0; i < T3; ++i) if (lb[i] == 2) { es += (double) y[i] * y[i]; eo += (double) A[i] * A[i]; }
                const double sd = 10 * std::log10 (eo / es);
                CHECK (worst > -0.3 && sd < (am > 60 ? -9 : -6), "Silk DE-ESS %.0f%% con voz brillante: vocales sin bajones (peor tramo %+.2f dB) · S %+.1f dB", am, worst, sd);
            }
        }
        Silk z; z.prepare (FS); z.setAmount (0); auto Z = x, Z2 = x; runBlocks (z, Z, Z2); double d = 0; for (size_t i = 0; i < T; ++i) d = std::max (d, (double) std::fabs (Z[i] - x[i])); CHECK (d == 0, "Silk 0%% intacto (dif %g)", d);
        for (float mx : { 0.f, 50.f })
        {
            Silk q; q.prepare (FS); q.setMode (1); q.setAmount (50); q.setMix (mx); q.setFreq (6500); auto A = x, B = x; runBlocks (q, A, B);
            double s0 = 0, s1 = 0, v0 = 0, v1 = 0; for (size_t i = 0; i < T; ++i) { if (lab[i] == 2) { s0 += (double) x[i] * x[i]; s1 += (double) A[i] * A[i]; } else { v0 += (double) x[i] * x[i]; v1 += (double) A[i] * A[i]; } }
            const double sd = 10 * std::log10 (s1 / s0), vd = 10 * std::log10 (v1 / v0);
            if (mx == 0) CHECK (sd < -18 && vd > -0.5, "Silk MUTE mix 0%%: S %+.1f dB, vocales %+.2f dB", sd, vd);
            else CHECK (sd < -4.5 && sd > -7.5 && vd > -0.5, "Silk MUTE mix 50%%: S %+.1f dB, vocales %+.2f dB", sd, vd);
        }
    }
    // ---------- ECHOLOGY
    {
        auto impulse = [&] (int engine, float pct, std::vector<float>& L, std::vector<float>& R) { Echology e; e.prepare (FS); for (int k = 0; k < 3; ++k) e.setAmount (k, k == engine ? pct : 0); L.assign ((size_t) FS * 3, 0); R = L; const size_t t0 = (size_t) FS / 2; L[t0] = R[t0] = 1; runBlocks (e, L, R); return t0; };
        auto peakNear = [&] (const std::vector<float>& a, size_t t0, double ms) { size_t c = t0 + (size_t) (ms / 1000 * FS); float m = 0; for (size_t i = c - 50; i < c + 600; ++i) m = std::max (m, std::fabs (a[i])); return m; };
        std::vector<float> L, R; size_t t0 = impulse (0, 100, L, R); CHECK (peakNear (L, t0, 100) > 0.05 && peakNear (L, t0, 50) < 1e-3, "Echology slapback a 100 ms (%.3f)", peakNear (L, t0, 100));
        t0 = impulse (1, 100, L, R); CHECK (peakNear (L, t0, 250) > 0.05 && peakNear (R, t0, 500) > 0.01 && peakNear (R, t0, 250) < 1e-3, "Echology stereo ping-pong L250/R500 (%.3f / %.3f)", peakNear (L, t0, 250), peakNear (R, t0, 500));
        t0 = impulse (2, 100, L, R); const double r1 = peakNear (L, t0, 500), r2 = peakNear (L, t0, 1000); CHECK (r2 < r1 && r2 > 0.02, "Echology long 500/1000 ms con feedback (%.3f → %.3f)", r1, r2);
        Echology e; e.prepare (FS); for (int k = 0; k < 3; ++k) e.setAmount (k, 0); auto x = noise (48000, .5f), X = x, X2 = x; runBlocks (e, X, X2); double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::fabs (X[i] - x[i])); CHECK (d == 0, "Echology 0%% intacto (dif %g)", d);
        Echology s; s.prepare (FS); for (int k = 0; k < 3; ++k) s.setAmount (k, 100); auto n = noise ((size_t) FS * 8, 1.f), N2 = n; runBlocks (s, n, N2); float wm = 0; for (size_t i = 0; i < n.size(); ++i) wm = std::max (wm, std::fabs (n[i])); CHECK (wm < 2.0f, "Echology estable al 100%% x3 (pico %.2f)", wm);
    }
    // ---------- TRIPLE SPACE (IR)
    {
        auto rt60 = [&] (const std::vector<float>& x) { std::vector<double> E (x.size()); double s = 0; for (size_t i = x.size(); i-- > 0;) { s += (double) x[i] * x[i]; E[i] = s; } size_t i5 = 0, i35 = 0; for (size_t i = 0; i < x.size(); ++i) { const double d = 10 * std::log10 (E[i] / E[0]); if (!i5 && d <= -5) i5 = i; if (d <= -35) { i35 = i; break; } } return (double) (i35 - i5) / FS * 2; };
        const char* nm[3] = { "Room", "Plate", "Hall" }; const double tgt[3] = { .4, 1.5, 3 };
        for (int s = 0; s < 3; ++s) { std::vector<float> L, R; tsComponent (FS, tsSpaces()[(size_t) s], 1, 7, L, R); const double r = rt60 (L); CHECK (std::fabs (r - tgt[s]) / tgt[s] < 0.12, "TripleSpace %s RT60 %.2f s (objetivo %.1f)", nm[s], r, tgt[s]); }
        std::vector<float> L, R; tsImpulse (FS, 1, L, R); double c = 0, a = 0, b = 0; for (size_t i = 0; i < L.size(); ++i) { c += (double) L[i] * R[i]; a += (double) L[i] * L[i]; b += (double) R[i] * R[i]; }
        CHECK (c / std::sqrt (a * b) < 0.3 && c / std::sqrt (a * b) > -0.1, "TripleSpace estéreo decorrelado (corr %.2f)", c / std::sqrt (a * b));
    }

    auto goertzel = [] (const std::vector<float>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0, c = 2 * std::cos (2 * kPi * f / FS); for (size_t i = a; i < b; ++i) { double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; } return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2) / ((double) (b - a) / 2.0); };
    // ---------- PREAMP 1073
    {
        Preamp1073 p; p.prepare (FS); p.set (true, 40, 0, 0, 0); std::vector<float> L (48000), R; for (size_t i = 0; i < L.size(); ++i) L[i] = 0.05f * (float) std::sin (2 * kPi * 1000 * i / FS); R = L; runBlocks (p, L, R);
        const double g = 20 * std::log10 (goertzel (L, 24000, 48000, 1000) / 0.05); CHECK (std::fabs (g) < 0.3, "Preamp a 40 = ganancia unidad (%+.2f dB)", g);
        Preamp1073 q; q.prepare (FS); q.set (true, 60, 0, 0, 0); std::vector<float> A (48000), B; for (size_t i = 0; i < A.size(); ++i) A[i] = 0.05f * (float) std::sin (2 * kPi * 100 * i / FS); B = A; runBlocks (q, A, B);
        const double f = goertzel (A, 24000, 48000, 100), h2 = 20 * std::log10 (goertzel (A, 24000, 48000, 200) / f), h3 = 20 * std::log10 (goertzel (A, 24000, 48000, 300) / f);
        CHECK (h2 > -60 && h2 < -25 && h3 > -60 && h3 < -25, "Preamp +20 dB: armónicos H2 %.1f / H3 %.1f dB (color analógico, sin distorsión dura)", h2, h3);
    }
    // ---------- INPUT: pendientes de LOW CUT / HIGH CUT
    {
        for (int sl = 0; sl < 3; ++sl)
        {
            double d[2]; for (int k = 0; k < 2; ++k) { InputStage in; in.prepare (FS); in.set (0, true, 1000, false, 20000, sl, sl); std::vector<float> x (48000); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.1f * (float) std::sin (2 * kPi * (k ? 250 : 125) * i / FS); auto L = x, R = x; runBlocks (in, L, R); d[k] = rmsDb (L, 24000, L.size()) - rmsDb (x, 24000, x.size()); }
            const double perOct = d[1] - d[0]; CHECK (std::fabs (perOct - dn::InputStage::kSlopeDb[sl]) < 1.5, "INPUT LOW CUT %d dB/oct: pendiente medida %.1f dB/oct", dn::InputStage::kSlopeDb[sl], perOct);
        }
    }
    // ---------- HARMONICS (transistores + compander 2.5:1 80 Hz–FOCUS · INTENSITY · MIX · OUTPUT)
    {
        auto sin1 = [] (double f, float a, size_t n) { std::vector<float> v (n); for (size_t i = 0; i < n; ++i) v[i] = a * (float) std::sin (2 * kPi * f * i / FS); return v; };
        for (auto [in, mx] : std::vector<std::pair<float, float>> { { 0.f, 50.f }, { 5.f, 0.f } })
        { Exciter x; x.prepare (FS); x.set (true, in, 0, 0, mx); auto L = noise (48000, .3f), R = L, L0 = L; runBlocks (x, L, R); double d = 0; for (size_t i = 48; i < L.size(); ++i) d = std::max (d, (double) std::fabs (L[i] - L0[i - 48]));
          CHECK (d == 0, "Harmonics %s = original exacta retrasada %d muestras (dif %g)", in == 0 ? "INTENSITY 0" : "MIX 0%", Exciter::latency(), d); }
        auto run = [&] (float in, float out, int fq, float mx, double f, float amp) { Exciter e; e.prepare (FS); e.set (true, in, out, fq, mx); auto s = sin1 (f, amp, 96000), t = s; runBlocks (e, s, t); return s; };
        auto rel = [&] (const std::vector<float>& s, double f0, double f) { return 20 * std::log10 (goertzel (s, 48000, 96000, f) / goertzel (s, 48000, 96000, f0)); };
        auto lvl = [&] (const std::vector<float>& s, const std::vector<float>& x) { return rmsDb (s, 48000, s.size()) - rmsDb (x, 48000, x.size()); };
        { const auto x = sin1 (1000, 0.003f, 96000); const double d = lvl (run (5, 0, 0, 100, 1000, 0.003f), x); CHECK (std::fabs (d) < 0.3, "Harmonics: con señal baja el nivel no cambia (%+.2f dB)", d); }
        { const auto x = sin1 (1000, 0.003f, 96000); const double d = lvl (run (5, 6, 0, 50, 1000, 0.003f), x); CHECK (std::fabs (d - 6) < 0.2, "Harmonics OUTPUT +6 dB → %+.2f dB", d); }
        for (int fq = 0; fq < 3; ++fq) { const auto x = sin1 (dn::Exciter::kFreqs[fq], 0.003f, 96000); const double d = lvl (run (5, 0, fq, 100, dn::Exciter::kFreqs[fq], 0.003f), x); CHECK (std::fabs (d) < 0.3, "Harmonics FOCUS %gk no ecualiza: %+.2f dB", dn::Exciter::kFreqs[fq] / 1000, d); }
        { const auto s = run (5, 0, 0, 100, 500, 0.18f); const double h2 = rel (s, 500, 1000), h3 = rel (s, 500, 1500), h2m = rel (run (5, 0, 0, 50, 500, 0.18f), 500, 1000);
          CHECK (h2 > -40 && h3 > -50 && std::fabs ((h2 - h2m) - 6) < 1.5, "Harmonics INTENSITY 5 (ganancia 50): 2.º %.1f dB, 3.º %.1f dB; MIX 50%%: 2.º %.1f dB", h2, h3, h2m); }
        double prev = -200; bool mono = true; char buf[256] = ""; int off = 0;
        for (float in : { 2.f, 4.f, 6.f, 8.f, 10.f }) { const auto s = run (in, 0, 0, 100, 500, 0.18f); const double h = 10 * std::log10 (std::pow (10.0, rel (s, 500, 1000) / 10) + std::pow (10.0, rel (s, 500, 1500) / 10)); if (h < prev) mono = false; prev = h; off += std::snprintf (buf + off, sizeof (buf) - (size_t) off, " %g:%.0f", in, h); }
        CHECK (mono, "Harmonics: los armónicos crecen con INTENSITY (dB):%s", buf);
        // compander: un tono FUERA de la banda 80 Hz–FOCUS no se comprime y satura más (por eso el carácter brillante)
        { const double outB = rel (run (2, 0, 0, 100, 6000, 0.25f), 6000, 12000), inB = rel (run (2, 0, 2, 100, 6000, 0.25f), 6000, 12000);
          CHECK (outB > inB + 1.5, "Harmonics compander: 6 kHz con FOCUS 3k (fuera de banda) %.1f dB vs FOCUS 10k (comprimido) %.1f dB", outB, inB); }
        for (auto [fq, amp] : std::vector<std::pair<int, float>> { { 0, 0.125f }, { 2, 0.125f } })
        { const auto z = run (10, 0, fq, 100, 10000, amp); const double a1 = rel (z, 10000, 18000), a2 = rel (z, 10000, 8000), a3 = rel (z, 10000, 14000);
          CHECK (a1 < -65 && a2 < -65 && a3 < -65, "Harmonics INTENSITY 10, FOCUS %s, 10 kHz a -18 dBFS sin aliasing: 18 k %.1f · 8 k %.1f · 14 k %.1f dB", fq ? "10k" : "3k", a1, a2, a3); }
    }
    // ---------- NOISE SUPPRESSOR (una perilla: baja el ruido de fondo, no toca la voz)
    {
        const int D = NoiseReduction::latency();
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i]; return 10 * std::log10 (e / (double) (b - a) + 1e-30); };
        // ruido blanco a −50 dBFS de fondo; "voz" (220 Hz con armónicos, −20 dBFS) 0,5 s sí / 0,5 s no
        std::normal_distribution<float> Gs (0, 1); const size_t T = 48000 * 8; std::vector<float> L (T), Nz (T), R;
        for (size_t i = 0; i < T; ++i) { Nz[i] = Gs (rng) * 0.00316f; const bool v = (i / 24000) % 2 == 1; double tone = 0; for (int h = 1; h <= 6; ++h) tone += std::sin (2 * kPi * 220 * h * i / FS) / h; L[i] = Nz[i] + (v ? 0.06f * (float) tone : 0.f); }
        R = L; auto L0 = L; NoiseReduction ns; ns.prepare (FS); ns.set (true, 70); runBlocks (ns, L, R);
        // pausas (solo ruido) después de adaptarse
        double nIn = 0, nOut = 0; int cnt = 0; for (size_t s0 = 48000 * 4; s0 + 24000 <= T; s0 += 48000) { nIn += rms (L0, s0 + 4000, s0 + 22000); nOut += rms (L, s0 + 4000 + D, s0 + 22000 + D); ++cnt; }
        const double red = (nOut - nIn) / cnt;
        // la voz: tono con ruido dentro (la parte del tono no debe cambiar más de 1 dB)
        const size_t v0 = 24000 * 13 + 3000; const double tg = 20 * std::log10 (goertzel (L, v0 + D, v0 + D + 18000, 220) / goertzel (L0, v0, v0 + 18000, 220));
        const double tg3 = 20 * std::log10 (goertzel (L, v0 + D, v0 + D + 18000, 660) / goertzel (L0, v0, v0 + 18000, 660));
        const double on2 = rms (L, 24000 * 13 + D, 24000 * 13 + D + 480) - rms (L0, 24000 * 13, 24000 * 13 + 480);   // primeros 10 ms de la palabra
        CHECK (red < -15 && std::fabs (tg) < 1 && std::fabs (tg3) < 1 && on2 > -3, "NS: ruido en pausas %.1f dB · voz 220 Hz %+.2f dB · 660 Hz %+.2f dB · inicio de palabra %+.1f dB", red, tg, tg3, on2);
        {   // nota sostenida de 4 s (con vibrato) sobre ruido: la voz no debe bajar a mitad de la nota
            const size_t T2 = 48000 * 7; std::vector<float> A (T2); double ph = 0;
            for (size_t i = 0; i < T2; ++i) { const double t = i / FS; ph += 2 * kPi * 220 * (1 + 0.01 * std::sin (2 * kPi * 5.5 * t)) / FS; double tone = 0; for (int h = 1; h <= 12; ++h) tone += std::sin (h * ph) / h;
              A[i] = Gs (rng) * 0.00316f + (t > 2 && t < 6 ? 0.06f * (float) tone : 0.f); }
            auto B = A, A0 = A; NoiseReduction n2; n2.prepare (FS); n2.set (true, 100); runBlocks (n2, A, B);
            double worst = 0; for (size_t s0 = 48000 * 2 + 12000; s0 + 12000 <= 48000 * 6; s0 += 12000) worst = std::min (worst, rms (A, s0 + D, s0 + D + 12000) - rms (A0, s0, s0 + 12000));
            CHECK (worst > -0.5, "NS: nota sostenida de 4 s sin bajones (peor tramo %+.2f dB)", worst);
        }
        NoiseReduction z; z.prepare (FS); z.set (true, 0); auto A = noise (24000, .2f), B = A, A0 = A; runBlocks (z, A, B); double d = 0; for (size_t i = (size_t) D; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - A0[i - (size_t) D])); CHECK (d == 0, "NS 0%% = retardo exacto (dif %g)", d);
    }
    // ---------- LIMITER (techo exacto, lookahead)
    {
        const int D = Limiter::latency(); Limiter lm; lm.prepare (FS); lm.set (true, 12, -1, 100);
        std::vector<float> A (48000), B; for (size_t i = 0; i < A.size(); ++i) A[i] = (float) (0.5 * std::sin (2 * kPi * 150 * i / FS) * (i >= 4800 && i < 5100 ? 1.9 : 1.0)); B = A; auto A0 = A; runBlocks (lm, A, B);
        double pk = 0; for (auto x : A) pk = std::max (pk, (double) std::fabs (x)); const double ceil = std::pow (10.0, -1 / 20.0);
        // en zona estable (sin picos cercanos) la salida es la entrada × ganancia con un mismo factor (sin distorsión)
        const size_t a0 = 36000; double rMin = 9, rMax = 0; for (size_t i = a0; i < a0 + 2000; ++i) if (std::fabs (A0[i - (size_t) D]) > 0.2) { const double r = A[i] / A0[i - (size_t) D]; rMin = std::min (rMin, r); rMax = std::max (rMax, r); }
        CHECK (pk <= ceil + 1e-6 && rMax - rMin < 0.02, "Limiter: pico de salida %.4f (techo %.4f), ganancia estable %.3f–%.3f", pk, ceil, rMin, rMax);
        Limiter z; z.prepare (FS); z.set (false, 12, -1, 100); auto C = noise (24000, .9f), E = C, C0 = C; runBlocks (z, C, E); double d = 0; for (size_t i = (size_t) D; i < C.size(); ++i) d = std::max (d, (double) std::fabs (C[i] - C0[i - (size_t) D])); CHECK (d == 0, "Limiter apagado = retardo exacto (dif %g)", d);
    }
    // ---------- URBAN TUNE (afinación dura): una voz desafinada 30 ct y con vibrato ±40 ct sale recta en la nota
    {
        PitchFix h; h.prepare (FS); h.setHard (true, 0); h.set (true, 0, 0, 100, 100, 50, 0);
        const size_t T = 48000 * 2; std::vector<float> L (T), R; double ph = 0;
        for (size_t i = 0; i < T; ++i) { const double c = 20 + 25 * std::sin (2 * kPi * 5.5 * i / FS); ph += 220 * std::pow (2.0, c / 1200) / FS; ph -= std::floor (ph); double v = 0; for (int k = 1; k <= 6; ++k) v += std::sin (2 * kPi * k * ph) / k; L[i] = (float) (0.2 * v); }
        R = L; runBlocks (h, L, R);
        // afinación de salida por ciclos (cruces por cero ascendentes) en 1,0–1,9 s
        std::vector<double> cents; double lastZ = -1; for (size_t i = 48000; i < 48000 * 19 / 10; ++i) if (L[i - 1] < 0 && L[i] >= 0) { const double z = (double) i - L[i] / (L[i] - L[i - 1]); if (lastZ > 0) cents.push_back (1200 * std::log2 (FS / (z - lastZ) / 220)); lastZ = z; }
        double mx = 0, mean = 0; for (auto c : cents) { mx = std::max (mx, std::fabs (c)); mean += c; } mean /= std::max<size_t> (1, cents.size());
        CHECK (mx < 12 && std::fabs (mean) < 4, "URBAN TUNE: vibrato ±25 ct + 20 ct alto → salida %.1f ct de media, máx %.1f ct (recta)", mean, mx);
    }
    // ---------- PITCH FIX (solo afina notas asentadas; entre notas no hace nada)
    {
        // genera una voz armónica con afinación c(t) en cents respecto a A4 y devuelve la afinación de salida por ciclo
        auto runTrack = [&] (std::function<double (double)> cents, float amount, double secs, std::vector<std::pair<double, double>>& outTrack, std::vector<std::pair<double, double>>* inTrack = nullptr, float trans = 0) {
            PitchFix q; q.prepare (FS); q.set (true, 9, PitchFix::Major, amount, trans >= 100 ? 100.f : 60.f, 50, trans); const size_t TT = (size_t) (FS * secs); std::vector<float> a (TT), b; double p2 = 0;
            for (size_t i = 0; i < TT; ++i) { p2 += 440 * std::pow (2.0, cents (i / FS) / 1200) / FS; p2 -= std::floor (p2); double v = 0; for (int h = 1; h <= 8; ++h) v += std::sin (2 * kPi * h * p2) / h; a[i] = (float) (0.2 * v); }
            auto meas = [&] (const std::vector<float>& sig, double lat, std::vector<std::pair<double, double>>& tr) { Biquad f; f.c = makeBiquad (BqType::LowPass, 700, FS, 0.7, 0); double pz = -1, prevY = 0;
                for (size_t i = 0; i < sig.size(); ++i) { const double y = f.process (sig[i]); if (prevY < 0 && y >= 0) { const double z = (double) i - 1 + prevY / (prevY - y); if (pz > 0) tr.push_back ({ (z - lat) / FS, 1200 * std::log2 (FS / (z - pz) / 440) }); pz = z; } prevY = y; } };
            if (inTrack) meas (a, 0, *inTrack);
            b = a; runBlocks (q, a, b); meas (a, 1024, outTrack); };
        auto stats = [] (const std::vector<std::pair<double, double>>& tr, double t0, double t1, double& mean, double& sd) { double s = 0, s2 = 0; int n = 0; for (auto& p : tr) if (p.first > t0 && p.first < t1) { s += p.second; s2 += p.second * p.second; ++n; } mean = s / std::max (1, n); sd = std::sqrt (std::max (0.0, s2 / std::max (1, n) - mean * mean)); };
        { std::vector<std::pair<double, double>> o; runTrack ([] (double) { return 30.0; }, 100, 3, o); double m, sd; stats (o, 1.0, 2.9, m, sd); CHECK (std::fabs (m) < 4, "PitchFix: nota asentada a +30 ct → %+.1f ct", m); }
        { std::vector<std::pair<double, double>> o, in; runTrack ([] (double t) { return 25 + 40 * std::sin (2 * kPi * 5.5 * t); }, 100, 3, o, &in); double mo, so, mi, si; stats (o, 1.0, 2.9, mo, so); stats (in, 1.0, 2.9, mi, si);
          CHECK (std::fabs (mo) < 8 && std::fabs (so / si - 1) < 0.2, "PitchFix: vibrato conservado (entrada %+.0f ±%.0f ct → salida %+.0f ±%.0f ct)", mi, si, mo, so); }
        { std::vector<std::pair<double, double>> o, in; runTrack ([] (double t) { return t < 1 ? 0.0 : t < 1.4 ? 200 * (t - 1) / 0.4 : 200.0; }, 100, 2.5, o, &in);   // ligado A4 → B4 en 400 ms
          double mo, so, mi, si; stats (o, 1.15, 1.25, mo, so); stats (in, 1.15, 1.25, mi, si); double me, se; stats (o, 2.0, 2.45, me, se);
          CHECK (std::fabs (mo - mi) < 15 && std::fabs (me - 200) < 6, "PitchFix: en la transición no corrige (entrada %+.0f ct, salida %+.0f ct) y luego afina B4 (%+.0f ct)", mi, mo, me); }
        { std::vector<std::pair<double, double>> o; runTrack ([] (double t) { return -45 + 12 * std::sin (2 * kPi * 4.5 * t); }, 100, 3, o); double m, sd; stats (o, 1.2, 2.9, m, sd);
          CHECK (std::fabs (m) < 6, "PitchFix: nota 45 ct baja (con movimiento) → %+.1f ct (a la nota de arriba)", m); }
        { std::vector<std::pair<double, double>> o; runTrack ([] (double) { return 100.0; }, 100, 3, o); double m, sd; stats (o, 1.0, 2.9, m, sd);   // A#4, fuera de La mayor → A4 o B4
          CHECK (std::fabs (m) < 6 || std::fabs (m - 200) < 6, "PitchFix: nota fuera de la escala (A#, en La mayor) → %+.0f ct (dentro de la escala)", m); }
        { std::vector<std::pair<double, double>> o0, o1, in; runTrack ([] (double t) { return t < 1 ? 0.0 : t < 1.4 ? 200 * (t - 1) / 0.4 : 200.0; }, 100, 2.5, o0, &in, 0); runTrack ([] (double t) { return t < 1 ? 0.0 : t < 1.4 ? 200 * (t - 1) / 0.4 : 200.0; }, 100, 2.5, o1, nullptr, 100);
          double a, sa, b, sb, mi, si; stats (o0, 1.12, 1.28, a, sa); stats (o1, 1.12, 1.28, b, sb); stats (in, 1.12, 1.28, mi, si);
          // con TRANSITION 100 % la voz en el ligado se lleva hacia las notas (se aleja de la entrada); con 0 % queda libre
          double d0 = 0, d1 = 0; int n0 = 0; for (auto& p : o0) if (p.first > 1.12 && p.first < 1.28) { d0 += std::fabs (p.second - 200 * (p.first - 1) / 0.4); ++n0; } int n1 = 0; for (auto& p : o1) if (p.first > 1.12 && p.first < 1.28) { d1 += std::fabs (p.second - 200 * (p.first - 1) / 0.4); ++n1; }
          d0 /= std::max (1, n0); d1 /= std::max (1, n1);
          CHECK (d1 > d0 + 15, "PitchFix TRANSITION: en el ligado la salida se aparta de la voz %.0f ct con 0%% y %.0f ct con 100%% (afecta los cambios de nota)", d0, d1); }
        { std::vector<std::pair<double, double>> o, o90, in; auto vib = [] (double t) { return 25 + 40 * std::sin (2 * kPi * 5.5 * t); }; runTrack (vib, 100, 3, o, &in, 100); runTrack (vib, 100, 3, o90, nullptr, 50);
          double m, sd, m2, sd2, mi, si; stats (o, 1.0, 2.9, m, sd); stats (o90, 1.0, 2.9, m2, sd2); stats (in, 1.0, 2.9, mi, si);
          CHECK (sd < si * 0.35 && std::fabs (m) < 8 && sd2 > si * 0.8, "PitchFix ROBOT (TRANSITION 100 %%, SPEED 100 %%): vibrato ±%.0f ct → ±%.0f ct (recto); con TRANSITION 50 %% sigue ±%.0f ct", si, sd, sd2); }
        PitchFix z; z.prepare (FS); z.set (true, 0, 0, 0, 50, 50); auto A = noise (24000, .2f), B = A, A0 = A; runBlocks (z, A, B); double d = 0; for (size_t i = 1024; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - A0[i - 1024])); CHECK (d == 0, "PitchFix AMOUNT 0%% = retardo exacto (dif %g)", d);
    }
    // ---------- QUAD BLEND
    {
        auto sine = [] (double fs, double f, float amp, double secs) { std::vector<float> v ((size_t) (fs * secs)); for (size_t i = 0; i < v.size(); ++i) v[i] = amp * (float) std::sin (2 * kPi * f * i / fs); return v; };
        const char* nm[4] = { "ENERGY", "WARMTH", "BODY", "PUNCH" }; const float ref = 0.17783f * 1.41421356f;   // 1 kHz a −18 dBFS RMS
        for (double fs : { 44100.0, 48000.0 })
            for (int e = 0; e < 4; ++e)
            {
                QuadBlend q; q.prepare (fs); float lv[5] {}; lv[e] = 100; q.setLevels (lv[0], lv[1], lv[2], lv[3], lv[4]); q.reset();
                auto x = sine (fs, 1000, ref, 2.5); x.resize (x.size() / 64 * 64); auto L = x, R = x; double grS = 0; int cnt = 0;
                for (size_t o = 0; o < L.size(); o += 64) { q.process (L.data() + o, R.data() + o, 64); if (o > (size_t) (fs * 1.5)) { grS += q.getGR (e); ++cnt; } }
                const double gr = grS / cnt, out = rmsDb (L, (size_t) (fs * 1.5), L.size()) - rmsDb (x, (size_t) (fs * 1.5), x.size());
                CHECK (std::fabs (gr - 1) < 0.25 && std::fabs (out) < 0.3, "QuadBlend %s @%gk calibración: GR %.2f dB, salida %+.2f dB", nm[e], fs / 1000, gr, out);
            }
        {   // valores por defecto (voz limpia 100 %, motores 0 %): la entrada retrasada exactamente 31 muestras
            QuadBlend q; q.prepare (FS); q.setLevels (0, 0, 0, 0, 100); q.reset(); auto A = noise (24000, .3f), B = A, A0 = A; runBlocks (q, A, B);
            double d = 0; for (size_t i = 31; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - A0[i - 31])); CHECK (d < 1e-6, "QuadBlend por defecto = voz limpia retrasada %d muestras (dif %g)", QuadBlend::latency(), d);
        }
        {   // fase: ruta comprimida + voz limpia suman en fase a 1 k y 8 kHz (señal baja, sin compresión)
            for (double f : { 1000.0, 8000.0 })
            {
                auto run = [&] (float pu, float cl) { QuadBlend q; q.prepare (FS); q.setLevels (0, 0, 0, pu, cl); q.reset(); auto x = sine (FS, f, 0.01f, 1.0), L = x, R = x; runBlocks (q, L, R, 64); return std::pow (10.0, (rmsDb (L, 24000, L.size()) - rmsDb (x, 24000, x.size())) / 20); };
                const double a = run (100, 0), b = run (0, 100), ab = run (100, 100);
                CHECK (std::fabs (20 * std::log10 (ab / (a + b))) < 0.15, "QuadBlend PUNCH+LIMPIA en fase a %g Hz (%+.2f dB del máximo coherente)", f, 20 * std::log10 (ab / (a + b)));
            }
        }
        {   // DRIVE +12 dB: una voz 12 dB más baja que la referencia comprime ≈1 dB y sale a su mismo nivel
            for (int e = 0; e < 4; ++e) { QuadBlend q; q.prepare (FS); float lv[5] {}; lv[e] = 100; q.setLevels (lv[0], lv[1], lv[2], lv[3], 0); q.setDrive (12); q.reset();
                auto x = sine (FS, 1000, ref / 3.98107f, 2.0), L = x, R = x; double gs = 0; int c = 0; for (size_t o = 0; o < L.size(); o += 64) { q.process (L.data() + o, R.data() + o, 64); if (o > 72000) { gs += q.getGR (e); ++c; } }
                const double out = rmsDb (L, 72000, L.size()) - rmsDb (x, 72000, x.size());
                CHECK (std::fabs (gs / c - 1) < 0.25 && std::fabs (out) < 0.3, "QuadBlend %s DRIVE +12 dB a -30 dBFS RMS: GR %.2f dB, salida %+.2f dB", nm[e], gs / c, out); }
        }
        {   // personalidades: con +12 dB sobre la referencia cada motor comprime distinto
            double g12[4]; for (int e = 0; e < 4; ++e) { QuadBlend q; q.prepare (FS); float lv[5] {}; lv[e] = 100; q.setLevels (lv[0], lv[1], lv[2], lv[3], 0); q.reset(); auto x = sine (FS, 1000, ref * 4, 2.0), L = x, R = x; double s = 0; int c = 0; for (size_t o = 0; o < L.size(); o += 64) { q.process (L.data() + o, R.data() + o, 64); if (o > 72000) { s += q.getGR (e); ++c; } } g12[e] = s / c; }
            CHECK (g12[0] > 12 && g12[3] > 12 && g12[1] < 10 && g12[2] < 10, "QuadBlend +12 dB: ENERGY %.1f · WARMTH %.1f · BODY %.1f · PUNCH %.1f dB de reducción", g12[0], g12[1], g12[2], g12[3]);
        }
    }

    auto sine = [] (double fs, double f, float amp, double secs) { std::vector<float> v ((size_t) (fs * secs)); for (size_t i = 0; i < v.size(); ++i) v[i] = amp * (float) std::sin (2 * kPi * f * i / fs); return v; };
    // ======================== cambios v-dic: AUTO GAIN · Sweet LC/HC + EQ · Triple DUCK/de-esser · Analog Doubler
    {   // LIMITER AUTO GAIN: con +12 dB de GAIN la salida queda al nivel de la entrada (y nunca pasa el techo)
        Limiter lm; lm.prepare (FS); lm.set (true, 12, -1, 100, true); auto L = sine (FS, 440, 0.05f, 2.0), R = L, x = L; runBlocks (lm, L, R);
        const int D = Limiter::latency(); double pk = 0; for (auto v : L) pk = std::max (pk, (double) std::fabs (v));
        const double d = rmsDb (L, 48000 + (size_t) D, L.size()) - rmsDb (x, 48000, x.size() - (size_t) D);
        Limiter l2; l2.prepare (FS); l2.set (true, 12, -1, 100, false); auto L2 = sine (FS, 440, 0.05f, 2.0), R2 = L2; runBlocks (l2, L2, R2); const double d2 = rmsDb (L2, 48000 + (size_t) D, L2.size()) - rmsDb (x, 48000, x.size() - (size_t) D);
        CHECK (std::fabs (d) < 0.3 && std::fabs (d2 - 12) < 0.3 && pk < 0.9, "Limiter AUTO GAIN: salida %+.2f dB (sin AUTO %+.2f dB), pico %.3f", d, d2, pk);
        // activar AUTO GAIN en marcha: sin saltos (la ganancia se mueve en ~40 ms)
        Limiter l3; l3.prepare (FS); l3.set (true, 12, -1, 100, false); auto S = sine (FS, 200, 0.05f, 1.0), T = S; double mx = 0; float prev = 0;
        for (size_t o = 0; o < S.size(); o += 128) { if (o == 24000) l3.set (true, 12, -1, 100, true); l3.process (S.data() + o, T.data() + o, 128); }
        for (size_t i = 1; i < S.size(); ++i) { mx = std::max (mx, (double) std::fabs (S[i] - prev)); prev = S[i]; }
        CHECK (mx < 0.03, "Limiter AUTO GAIN al activarse: salto máximo entre muestras %.4f (seno 200 Hz)", mx);
    }
    {   // SWEET TRICK: todo apagado = señal intacta · LOW/HIGH CUT · bandas = lo que dibuja la gráfica
        SweetTrick st; st.prepare (FS); st.setAmount (0); SweetSettings S; st.setEq (S); st.reset(); auto L = noise (48000, .3f), R = L, L0 = L; runBlocks (st, L, R);
        double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max (d, (double) std::fabs (L[i] - L0[i])); CHECK (d == 0, "Sweet: MIX 0 y EQ apagado = señal exacta (dif %g)", d);
        auto meas = [&] (SweetSettings Q, double f) { SweetTrick t; t.prepare (FS); t.setAmount (Q.amt * 100); t.setEq (Q); t.reset(); auto a = sine (FS, f, 0.1f, 1.5), b = a, x = a; runBlocks (t, a, b); return rmsDb (a, 36000, a.size()) - rmsDb (x, 36000, x.size()); };
        SweetSettings A; A.amt = 0; A.lcOn = true; A.lc = 200; A.lcSl = 1; A.hcOn = true; A.hc = 6000; A.hcSl = 2;
        const double a50 = meas (A, 50), a1k = meas (A, 1000), a16k = meas (A, 16000);
        CHECK (a50 < -40 && std::fabs (a1k) < 0.3 && a16k < -60, "Sweet LOW CUT 200/24 dB + HIGH CUT 6k/48 dB: 50 Hz %.1f · 1 kHz %+.2f · 16 kHz %.1f dB", a50, a1k, a16k);
        SweetSettings B; B.amt = 0.5f; B.b[0] = { true, 0, 1000, 6, 1 }; B.b[1] = { true, 1, 120, -4, 0.7f }; B.b[2] = { true, 3, 5000, 0, 4 };
        double worst = 0; for (double f : { 80.0, 300.0, 1000.0, 2500.0, 5000.0, 9000.0 }) worst = std::max (worst, std::fabs (meas (B, f) - SweetTrick::totalDb (B, f)));
        CHECK (worst < 0.35, "Sweet EQ (Pultec 50%% + Bell + Shelf + Notch): DSP = gráfica (error máx %.2f dB)", worst);
        // encender/apagar bandas y cambiar tipo en marcha: sin clics
        SweetTrick t; t.prepare (FS); t.setAmount (0); SweetSettings C; t.setEq (C); t.reset(); auto a = sine (FS, 150, 0.3f, 1.0), b = a; double mj = 0; float pv = 0;
        for (size_t o = 0; o < a.size(); o += 128) { if (o == 9600) { C.b[0] = { true, 0, 150, 12, 2 }; C.lcOn = true; C.lc = 120; t.setEq (C); } if (o == 24000) { C.b[0].type = 3; C.lcSl = 2; t.setEq (C); } if (o == 38400) { C = {}; t.setEq (C); } t.process (a.data() + o, b.data() + o, 128); }
        for (size_t i = 1; i < a.size(); ++i) { mj = std::max (mj, (double) std::fabs (a[i] - pv)); pv = a[i]; }
        CHECK (mj < 0.25, "Sweet EQ en marcha (activar banda +12, cambiar a Notch, pendiente, apagar): salto máx %.3f (seno 150 Hz 0.3 → máx natural %.3f)", mj, 0.3 * 2 * 3.14159 * 150 / FS * 4);
    }
    {   // TRIPLE SPACE: DUCK y de-esser solo actúan sobre la húmeda
        TripleSpaceDucker dk; dk.prepare (FS); dk.setAmount (100); dk.setRelease (300);
        float g = 1; for (int i = 0; i < 24000; ++i) g = dk.next (0.3f * std::fabs (std::sin (i * 0.05f)));        // voz fuerte
        const float gLoud = g; int rec = 0; for (int i = 0; i < 96000; ++i) { g = dk.next (0); if (g > 0.9f && ! rec) rec = i; }
        CHECK (gLoud < 0.15f && rec > 4800 && rec < 48000, "Triple DUCK 100%%: húmeda a %.1f dB mientras suena, se recupera al 90%% en %.0f ms (RELEASE 300 ms)", 20 * std::log10 (gLoud), rec / 48.0);
        TripleSpaceDucker d0; d0.prepare (FS); d0.setAmount (0); float g0 = 1; for (int i = 0; i < 24000; ++i) g0 = d0.next (0.5f); CHECK (g0 == 1.f, "Triple DUCK 0%% = sin efecto (%.3f)", g0);
        auto sib = [&] (double f) { TripleSpaceWetEQ w; w.prepare (FS, 13000); w.setPreDelayMs (0); double si = 0, so = 0; for (int i = 0; i < 48000; ++i) { const float x = 0.3f * (float) std::sin (2 * 3.14159265 * f * i / FS); const float y = w.deEss (x); if (i > 24000) { si += x * x; so += y * y; } } return 10 * std::log10 (so / si); };
        const double s7k = sib (7500), s500 = sib (500), s200 = sib (200);
        CHECK (s7k < -9 && std::fabs (s500) < 0.5 && std::fabs (s200) < 0.5, "Triple de-esser del envío: «s» 7,5 kHz %.1f dB · voz 500 Hz %+.2f · 200 Hz %+.2f dB", s7k, s500, s200);
    }
    {   // ANALOG DOUBLER
        AnalogDoubler a; a.prepare (FS); a.setMix (0); a.reset(); auto L = noise (48000, .3f), R = L, L0 = L, R0 = R; runBlocks (a, L, R);
        double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max (d, (double) std::fabs (L[i] - L0[i]) + std::fabs (R[i] - R0[i])); CHECK (d == 0, "Doubler MIX 0 = señal exacta (dif %g)", d);
        auto run = [&] (float width, float drift, std::vector<float>& l, std::vector<float>& r) { AnalogDoubler b; b.prepare (FS); b.setMix (60); b.setWidth (width); b.setDrift (drift); b.setSpeed (40); b.setWarmth (30); b.setTiming (24); b.reset(); l = sine (FS, 220, 0.3f, 12.0); r = l; runBlocks (b, l, r); };
        std::vector<float> l, r; run (100, 50, l, r); double sl = 0, sr = 0, slr = 0, mj = 0; bool fin = true;
        for (size_t i = 24000; i < l.size(); ++i) { sl += l[i] * l[i]; sr += r[i] * r[i]; slr += l[i] * r[i]; fin &= std::isfinite (l[i]) && std::isfinite (r[i]); if (i) mj = std::max (mj, (double) std::fabs (l[i] - l[i - 1])); }
        const double corr = slr / std::sqrt (sl * sr);
        std::vector<float> l0, r0; run (0, 50, l0, r0); double dm = 0; for (size_t i = 0; i < l0.size(); ++i) dm = std::max (dm, (double) std::fabs (l0[i] - r0[i]));
        CHECK (fin && corr < 0.97 && dm < 1e-6 && mj < 0.06, "Doubler: WIDTH 100 correlación L/R %.3f · WIDTH 0 mono (dif %g) · sin clics (salto máx %.4f)", corr, dm, mj);
        // no es un chorus: el retardo deriva de forma NO periódica → la autocorrelación de la envolvente de la diferencia no tiene picos fuertes
        std::vector<float> e; for (size_t i = 24000; i + 480 < l.size(); i += 480) { double s = 0; for (size_t k = 0; k < 480; ++k) s += std::fabs (l[i + k] - r[i + k]); e.push_back ((float) s); }
        double mean = 0; for (auto v : e) mean += v; mean /= (double) e.size(); double v0 = 0; for (auto v : e) v0 += (v - mean) * (v - mean);
        double pkAc = 0; bool crossed = false; for (size_t lag = 1; lag < e.size() / 3; ++lag) { double s = 0; for (size_t i = 0; i + lag < e.size(); ++i) s += (e[i] - mean) * (e[i + lag] - mean); s /= v0; if (s < 0) crossed = true; if (crossed) pkAc = std::max (pkAc, s); }   // tras el primer cruce por cero: un LFO vuelve a ~1
        CHECK (pkAc < 0.6, "Doubler: modulación aleatoria (pico de autocorrelación %.2f, un LFO de chorus daría ~1)", pkAc);
        // nivel: MIX al 100 %% no salta de volumen más de ~3 dB
        AnalogDoubler c; c.prepare (FS); c.setMix (100); c.reset(); auto m = noise (96000, .2f), mr = m, m0 = m; runBlocks (c, m, mr); const double lv = rmsDb (m, 24000, m.size()) - rmsDb (m0, 24000, m0.size());
        CHECK (std::fabs (lv) < 3, "Doubler MIX 100%%: nivel %+.2f dB respecto a la voz", lv);
    }

    {   // SWEET EQ DINÁMICO: la banda baja solo cuando SU zona suena fuerte
        auto dyn = [&] (double f, float amp, bool autoThr) { SweetTrick t; t.prepare (FS); t.setAmount (0); SweetSettings Q; Q.b[0] = { true, 0, 3000, 0, 1.5f, true, -6, -30 }; Q.autoThr = autoThr; t.setEq (Q); t.reset();
            auto a = sine (FS, f, amp, 2.0), b = a, x = a; runBlocks (t, a, b, 128); return rmsDb (a, 72000, a.size()) - rmsDb (x, 72000, x.size()); };
        const double loud = dyn (3000, 0.3f, false), quiet = dyn (3000, 0.003f, false), other = dyn (300, 0.3f, false);
        CHECK (std::fabs (loud + 6) < 0.6 && std::fabs (quiet) < 0.3 && std::fabs (other) < 0.5, "Sweet EQ dinámico (Bell 3 kHz, RANGE −6, umbral −30): 3 kHz fuerte %+.2f · 3 kHz suave %+.2f · 300 Hz fuerte %+.2f dB", loud, quiet, other);
        // umbral AUTO (proporción): toda la voz 12 dB más fuerte NO dispara (sin cambios de volumen solos); solo la zona de 3 kHz +12 dB SÍ
        auto two = [&] (float g3After, float gAllAfter) { SweetTrick t; t.prepare (FS); t.setAmount (0); SweetSettings Q; Q.b[0] = { true, 0, 3000, 0, 1.5f, true, -6, -30 }; Q.autoThr = true; t.setEq (Q); t.reset();
            const auto lo = sine (FS, 300, 0.05f, 8.0), hi = sine (FS, 3000, 0.02f, 8.0); std::vector<float> x (lo.size());
            for (size_t i = 0; i < x.size(); ++i) { const bool after = i >= (size_t) (6 * FS); x[i] = (lo[i] + hi[i] * (after ? g3After : 1.f)) * (after ? gAllAfter : 1.f); }
            auto a = x, b = x; runBlocks (t, a, b, 128);
            return std::make_pair (rmsDb (a, (size_t) (5 * FS), (size_t) (6 * FS)) - rmsDb (x, (size_t) (5 * FS), (size_t) (6 * FS)), rmsDb (a, (size_t) (6.2 * FS), (size_t) (6.8 * FS)) - rmsDb (x, (size_t) (6.2 * FS), (size_t) (6.8 * FS))); };
        { const auto L4 = two (1.f, 4.f), Z4 = two (4.f, 1.f);
          CHECK (std::fabs (L4.first) < 0.5 && std::fabs (L4.second) < 0.5 && Z4.second < -1.5, "Sweet EQ dinámico AUTO: habitual %+.2f · voz entera +12 dB %+.2f (no reacciona al volumen) · solo 3 kHz +12 dB %+.2f dB", L4.first, L4.second, Z4.second); }
        SweetTrick tc; tc.prepare (FS); tc.setAmount (0); SweetSettings Qc; Qc.b[0] = { true, 0, 3000, 0, 1.5f, true, -6, -30 }; Qc.autoThr = false; tc.setEq (Qc); tc.reset();
        auto a = sine (FS, 3000, 0.05f, 8.0); for (size_t i = (size_t) (6 * FS); i < a.size(); ++i) a[i] *= 4.f; { auto b = a; runBlocks (tc, a, b, 128); }
        double mj = 0; float pv = 0; for (size_t i = 1; i < a.size(); ++i) { mj = std::max (mj, (double) std::fabs (a[i] - pv)); pv = a[i]; }
        CHECK (mj < 0.33, "Sweet EQ dinámico sin clics al actuar (salto máx %.3f, máx natural %.3f)", mj, 0.2 * 2 * 3.14159 * 3000 / FS);
    }

    {   // OUTPUT CLIPPER: GAIN → recorte; lo que sale nunca pasa del CEILING · apagado = solo ganancia
        for (int m = 0; m < 3; ++m)
        {
            OutputStage o; o.prepare (FS); o.set (0, true, true, m, -1); o.reset(); auto a = sine (FS, 180, 2.0f, 1.0), b = a; float pl = 0, pr = 0, pk = 0;
            for (size_t i = 0; i < a.size(); i += 128) { o.process (a.data() + i, b.data() + i, (int) std::min ((size_t) 128, a.size() - i), pl, pr); }
            for (size_t i = 4800; i < a.size(); ++i) pk = std::max (pk, std::fabs (a[i]));
            const char* nm[3] = { "SOFT", "HARD", "LIMIT" };
            CHECK (pk <= (float) dbToGain (-1) + 1e-4f && pk > (float) dbToGain (-2.5), "OUTPUT clipper %s: seno de pico +6 dBFS → pico %.4f (techo %.4f)", nm[m], pk, (float) dbToGain (-1));
        }
        OutputStage o; o.prepare (FS); o.set (6, true, false, 1, -1); o.reset(); auto a = sine (FS, 180, 0.1f, 0.5), b = a, x = a; float pl, pr; for (size_t i = 0; i < a.size(); i += 128) o.process (a.data() + i, b.data() + i, (int) std::min ((size_t) 128, a.size() - i), pl, pr);
        double d = 0; for (size_t i = 19200; i < a.size(); ++i) d = std::max (d, (double) std::fabs (a[i] - x[i] * (float) dbToGain (6))); CHECK (d < 1e-5, "OUTPUT clipper apagado = solo GAIN (dif %g)", d);
        // activar el clipper en marcha con la señal muy por encima del techo: sin clic
        OutputStage q; q.prepare (FS); q.set (0, true, false, 1, -1); q.reset(); auto c = sine (FS, 150, 1.6f, 1.0), e = c; double mj = 0; float pv = 0;
        for (size_t i = 0; i < c.size(); i += 128) { if (i == 24064) q.set (0, true, true, 1, -1); q.process (c.data() + i, e.data() + i, (int) std::min ((size_t) 128, c.size() - i), pl, pr); }
        for (size_t i = 24000; i < c.size(); ++i) { if (i > 24000) mj = std::max (mj, (double) std::fabs (c[i] - pv)); pv = c[i]; }
        CHECK (mj < 0.2, "OUTPUT clipper al activarse: salto máx %.3f (natural %.3f)", mj, 1.6 * 2 * 3.14159 * 150 / FS);
    }

    {   // OUTPUT clipper encendido pero la señal por debajo del techo: sale idéntica y no marca reducción
        for (int m = 0; m < 3; ++m)
        {
            OutputStage o; o.prepare (FS); o.set (0, true, true, m, -12); o.reset(); auto a = noise (48000, 0.05f), b = a, x = a; float pl, pr, grMax = 0;   // ruido a ≈ −32 dBFS de pico, techo −12
            for (size_t i = 0; i < a.size(); i += 128) { o.process (a.data() + i, b.data() + i, (int) std::min ((size_t) 128, a.size() - i), pl, pr); grMax = std::max (grMax, o.getGRDb()); }
            double d = 0; for (size_t i = 4800; i < a.size(); ++i) d = std::max (d, (double) std::fabs (a[i] - x[i]));
            const char* nm[3] = { "SOFT", "HARD", "LIMIT" };
            CHECK (d < 1e-6 && grMax < 0.01f, "OUTPUT clipper %s bajo el techo: señal idéntica (dif %g), reducción marcada %.2f dB", nm[m], d, grMax);
        }
        OutputStage o; o.prepare (FS); o.set (0, true, true, 1, -12); o.reset(); auto a = sine (FS, 100, (float) dbToGain (-6), 1.0), b = a; float pl, pr, g2 = 0;
        for (size_t i = 0; i < a.size(); i += 128) { o.process (a.data() + i, b.data() + i, (int) std::min ((size_t) 128, a.size() - i), pl, pr); if (i > 4800) g2 = std::max (g2, o.getGRDb()); }
        CHECK (std::fabs (g2 - 6) < 0.3, "OUTPUT clipper HARD: pico −6 dBFS con techo −12 → reducción marcada %.2f dB (esperado 6)", g2);
    }

    {   // el GAIN va DESPUÉS del clipper: no cambia cuánto se recorta, solo el nivel final
        auto run = [&] (float gain, float& grOut) { OutputStage o; o.prepare (FS); o.set (gain, true, true, 1, -12); o.reset(); auto a = sine (FS, 100, 0.5f, 1.0), b = a; float pl, pr, pk = 0; grOut = 0;
            for (size_t i = 0; i < a.size(); i += 128) { o.process (a.data() + i, b.data() + i, (int) std::min ((size_t) 128, a.size() - i), pl, pr); if (i > 24000) grOut = std::max (grOut, o.getGRDb()); }
            for (size_t i = 24000; i < a.size(); ++i) pk = std::max (pk, std::fabs (a[i])); return (float) gainToDb (pk); };
        float g0, g9; const float p0 = run (0, g0), p9 = run (-9, g9);
        CHECK (std::fabs (g0 - g9) < 0.05f && std::fabs (p0 + 12) < 0.1f && std::fabs (p9 + 21) < 0.1f, "OUTPUT: GAIN después del clipper (reducción %.2f / %.2f dB igual; pico %.2f → %.2f dBFS con GAIN −9)", g0, g9, p0, p9);
    }

    // ---------- AVANZADOS (reverb Pro-R · delay H-Delay · Dual Comp · Silk)
    {   // TRIPLE SPACE: forma por defecto = IR de siempre (bit a bit)
        std::vector<float> a, b, c, d; tsImpulse (FS, 1.3, a, b); TSShape X; X.k = 1.3; tsImpulse (FS, X, c, d);
        bool same = a.size() == c.size(); for (size_t i = 0; same && i < a.size(); ++i) same = a[i] == c[i] && b[i] == d[i];
        CHECK (same, "TripleSpace avanzado por defecto = IR idéntica (%d muestras)", (int) a.size());
        // LOW DECAY ×2: más graves en la cola · HIGH DECAY ×0.5: menos agudos en la cola
        auto bandTail = [&] (const std::vector<float>& L, double f0, double f1) { Biquad h, l; h.c = makeBiquad (BqType::HighPass, f0, FS, 0.7071, 0); l.c = makeBiquad (BqType::LowPass, f1, FS, 0.7071, 0);
            double e = 0; const size_t s0 = (size_t) (FS * 1.0); for (size_t i = 0; i < L.size(); ++i) { const float y = l.process (h.process (L[i])); if (i > s0) e += (double) y * y; } return 10 * std::log10 (e + 1e-30); };
        TSShape lo = X; lo.lo = 2; std::vector<float> e, f; tsImpulse (FS, lo, e, f);
        TSShape hi = X; hi.hi = 0.5; std::vector<float> g, h; tsImpulse (FS, hi, g, h);
        const double lb0 = bandTail (a, 30, 200), lb1 = bandTail (e, 30, 200), hb0 = bandTail (a, 4000, 12000), hb1 = bandTail (g, 4000, 12000);
        CHECK (lb1 > lb0 + 3, "TripleSpace LOW DECAY x2: cola grave %+.1f dB", lb1 - lb0);
        CHECK (hb1 < hb0 - 3, "TripleSpace HIGH DECAY x0.5: cola aguda %+.1f dB", hb1 - hb0);
        TSShape z = X; z.w[0] = z.w[1] = z.w[2] = 0; std::vector<float> m, n; tsImpulse (FS, z, m, n); double mx = 0; for (auto v : m) mx = std::max (mx, (double) std::fabs (v));
        CHECK (mx == 0, "TripleSpace ROOM/PLATE/HALL a 0: muda (%g)", mx);
        TSShape ds = X; ds.dist = 1; std::vector<float> o, q; tsImpulse (FS, ds, o, q); auto early = [&] (const std::vector<float>& L) { double s2 = 0; for (size_t i = 0; i < (size_t) (FS * 0.02); ++i) s2 += (double) L[i] * L[i]; return 10 * std::log10 (s2 + 1e-30); };
        CHECK (early (o) < early (a) - 3, "TripleSpace DISTANCE 100%%: arranque más suave (%+.1f dB en 20 ms)", early (o) - early (a));
    }
    {   // ECHOLOGY: FEEDBACK manual, MODULATION, ANALOG/LO-FI, HPF; todo estable
        auto imp = [&] (int engine, Echology::Adv A, std::vector<float>& L, std::vector<float>& R) { Echology e; e.prepare (FS); for (int k = 0; k < 3; ++k) e.setAmount (k, k == engine ? 100 : 0); e.setAdvanced (engine, A); L.assign ((size_t) FS * 4, 0); R = L; const size_t t0 = (size_t) FS / 2; L[t0] = R[t0] = 1; runBlocks (e, L, R); return t0; };
        auto pk = [&] (const std::vector<float>& v, size_t at, int ms) { const size_t c = at + (size_t) (ms * FS / 1000); float m = 0; for (size_t i = c - 30; i < c + 30 && i < v.size(); ++i) m = std::max (m, std::fabs (v[i])); return m; };
        std::vector<float> L, R; Echology::Adv A; A.fb = 0.8f; size_t t0 = imp (0, A, L, R);
        CHECK (pk (L, t0, 300) > 0.02 && pk (L, t0, 100) > pk (L, t0, 300), "Echology slapback con FEEDBACK 80%%: repeticiones (%.3f, %.3f)", pk (L, t0, 100), pk (L, t0, 300));
        std::vector<float> L2, R2; Echology::Adv B; t0 = imp (2, B, L2, R2); std::vector<float> L3, R3; Echology::Adv C; C.fb = 0.85f; imp (2, C, L3, R3);
        CHECK (pk (L3, t0, 2000) > pk (L2, t0, 2000) * 2, "Echology long FEEDBACK 85%% > AUTO a los 2 s (%.3f vs %.3f)", pk (L3, t0, 2000), pk (L2, t0, 2000));
        std::vector<float> L4, R4; Echology::Adv H; H.fb = 0.6f; H.hpf = 1500; imp (2, H, L4, R4); auto lowE = [&] (const std::vector<float>& v) { Biquad l; l.c = makeBiquad (BqType::LowPass, 300, FS, 0.7071, 0); double e = 0; for (size_t i = (size_t) FS; i < v.size(); ++i) { const float y = l.process (v[i]); e += (double) y * y; } return e; };
        std::vector<float> L5, R5; Echology::Adv H0; H0.fb = 0.6f; imp (2, H0, L5, R5);
        CHECK (lowE (L4) < lowE (L5) * 0.25, "Echology HPF 1,5 kHz en el lazo: graves de la cola %.1f dB", 10 * std::log10 (lowE (L4) / (lowE (L5) + 1e-30)));
        Echology s; s.prepare (FS); for (int k = 0; k < 3; ++k) { s.setAmount (k, 100); Echology::Adv X; X.fb = 0.95f; X.modDepth = 100; X.modRate = 4; X.analog = 100; X.lofi = 100; s.setAdvanced (k, X); }
        auto n = noise ((size_t) FS * 8, 1.f), N2 = n; runBlocks (s, n, N2); float wm = 0; bool fin = true; for (size_t i = 0; i < n.size(); ++i) { wm = std::max (wm, std::fabs (n[i])); fin &= std::isfinite (n[i]); }
        CHECK (fin && wm < 2.0f, "Echology avanzado al máximo x3 estable (pico %.2f)", wm);
        auto y0 = noise ((size_t) FS * 2, .3f); auto mrun = [&] (float depth) { Echology m; m.prepare (FS); m.setAmount (2, 100); Echology::Adv M; M.modDepth = depth; m.setAdvanced (2, M); auto a = y0, b = y0; runBlocks (m, a, b); return a; };
        const auto ya = mrun (0), yb = mrun (60); double dm = 0; for (size_t i = 0; i < ya.size(); ++i) dm = std::max (dm, (double) std::fabs (ya[i] - yb[i]));
        CHECK (dm > 1e-3, "Echology MODULATION cambia los ecos (dif %.3f)", dm);
    }
    {   // DUAL COMP: RATIO, INPUT, FET apagado, SIDECHAIN HPF
        const size_t T = (size_t) FS * 4; auto x = noise (T, .5f);
        auto run = [&] (DualComp::Adv a, float& fet, float& opto) { DualComp c; c.prepare (FS); c.setAdvanced (a); c.setAmount (60); auto L = x, R = x; fet = opto = 0;
            for (size_t o = 0; o < T; o += 128) { c.process (L.data() + o, R.data() + o, 128); if (o > T / 2) { fet = std::max (fet, c.getFetGR()); opto = std::max (opto, c.getOptoGR()); } } return L; };
        float f0, o0, f1, o1, f2, o2, f3, o3; DualComp::Adv d; run (d, f0, o0);
        DualComp::Adv r6 = d; r6.fetIn = 6; float fa, oa; run (r6, fa, oa); DualComp::Adv r = r6; r.ratio = 3; run (r, f1, o1); DualComp::Adv in = d; in.fetIn = 10; run (in, f2, o2); DualComp::Adv off = d; off.fetOn = false; off.optoOn = false; auto Lo = run (off, f3, o3);
        CHECK (f1 > fa + 1.5f, "DualComp RATIO 20:1 comprime más que 4:1 (FET %.1f vs %.1f dB, INPUT +6)", f1, fa);
        CHECK (f2 > f0 + 2, "DualComp FET INPUT +10: más reducción (%.1f vs %.1f dB)", f2, f0);
        CHECK (f3 == 0 && o3 == 0, "DualComp FET y OPTO apagados: sin reducción (%.1f / %.1f)", f3, o3);
        DualComp::Adv sc = d; sc.scHp = 250; float f4, o4; auto Ls = run (sc, f4, o4); bool fin = true; for (auto v : Ls) fin &= std::isfinite (v);
        DualComp::Adv lm = d; lm.limit = true; lm.peak = 8; float f5, o5; run (lm, f5, o5);
        CHECK (fin && o5 > o0, "DualComp OPTO LIMIT + PEAK: más reducción óptica (%.1f vs %.1f dB)", o5, o0);
    }
    {   // SILK: THRESHOLD, RANGE, banda completa
        const size_t T = (size_t) FS * 4; std::vector<float> x (T); std::mt19937 r3 (5); std::uniform_real_distribution<float> u (-1, 1); Biquad bp; bp.c = makeBiquad (BqType::BandPass, 7000, FS, 1.5, 0);
        for (size_t i = 0; i < T; ++i) { const double t = (double) i / FS; const bool s = std::fmod (t, 0.5) < 0.12; x[i] = (float) (0.3 * std::sin (2 * kPi * 220 * t) + (s ? 1.2 * bp.process (u (r3)) : 0)); }
        auto gr = [&] (Silk::Adv a) { Silk s; s.prepare (FS); s.setAdvanced (a); s.setAmount (60); s.setFreq (7000); auto L = x, R = x; float g = 0; for (size_t o = 0; o < T; o += 128) { s.process (L.data() + o, R.data() + o, 128); g = std::max (g, s.getGR()); } return g; };
        Silk::Adv d; const float g0 = gr (d); Silk::Adv t = d; t.thr = 12; const float g1 = gr (t); Silk::Adv c = d; c.range = 3; const float g2 = gr (c); Silk::Adv w = d; w.wide = true; const float g3 = gr (w);
        CHECK (g1 < g0 - 1, "Silk THRESHOLD +12: menos reducción (%.1f vs %.1f dB)", g1, g0);
        CHECK (g2 <= 3.05f && g0 > 3.5f, "Silk RANGE 3 dB: tope (%.1f, sin tope %.1f)", g2, g0);
        CHECK (g3 > 1, "Silk banda completa activa (%.1f dB)", g3);
    }

    {   // REVERB por capas: PRE-DELAY propio, capa apagada, DECAY de capa, EQ de la reverb
        TSShape X; X.k = 1; X.w[0] = X.w[1] = 0; X.pre[2] = 0.1; std::vector<float> L, R; tsImpulse (FS, X, L, R);
        double e0 = 0; for (size_t i = 0; i < (size_t) (FS * 0.099); ++i) e0 += (double) L[i] * L[i];
        CHECK (e0 == 0, "Reverb capa HALL con PRE-DELAY 100 ms: nada antes de 100 ms (%g)", e0);
        TSShape A; A.k = 1; A.dk[2] = 2; std::vector<float> a, b; tsImpulse (FS, A, a, b); std::vector<float> c, d; tsImpulse (FS, 1.0, c, d);
        CHECK (a.size() > c.size() * 1.5, "Reverb DECAY de HALL x2: cola más larga (%d vs %d muestras)", (int) a.size(), (int) c.size());
        TripleSpaceWetEQ w; w.prepare (FS, 4800); std::array<TripleSpaceWetEQ::EqBand, 4> eb; eb[0].on = true; eb[0].type = 0; eb[0].f = 1000; eb[0].g = 12; eb[0].q = 1; w.setEq (eb);
        TripleSpaceWetEQ w0; w0.prepare (FS, 4800);
        double p1 = 0, p0 = 0; for (int i = 0; i < 48000; ++i) { const float x = (float) std::sin (2 * kPi * 1000 * i / FS) * 0.1f; const float y1 = w.process (x, x), y0 = w0.process (x, x); if (i > 24000) { p1 += (double) y1 * y1; p0 += (double) y0 * y0; } }
        CHECK (10 * std::log10 (p1 / p0) > 10, "Reverb EQ banda +12 dB en 1 kHz: %+.1f dB", 10 * std::log10 (p1 / p0));
    }
    {   // DELAY: SERIAL, DUCKING total, MIX general, DUCK manual
        auto run = [&] (std::function<void (Echology&)> cfg, std::vector<float>& L) { Echology e; e.prepare (FS); cfg (e); L.assign ((size_t) FS * 3, 0); auto R = L; L[(size_t) FS / 2] = R[(size_t) FS / 2] = 1; runBlocks (e, L, R); };
        auto pkAt = [&] (const std::vector<float>& v, double t) { const size_t c = (size_t) ((0.5 + t) * FS); float m = 0; for (size_t i = c - 40; i < c + 40; ++i) m = std::max (m, std::fabs (v[i])); return m; };
        std::vector<float> P, S; auto both = [] (Echology& e) { e.setAmount (0, 100); e.setAmount (1, 0); e.setAmount (2, 100); };
        run ([&] (Echology& e) { both (e); }, P); run ([&] (Echology& e) { both (e); e.setGlobal (true, false, 0, 1); }, S);
        CHECK (pkAt (S, 0.6) > pkAt (P, 0.6) + 0.01, "Delay SERIAL: eco del eco (slap 100 + long 500 = 600 ms: %.3f vs %.3f)", pkAt (S, 0.6), pkAt (P, 0.6));
        std::vector<float> M; run ([&] (Echology& e) { both (e); e.setGlobal (false, false, 0, 0); }, M); float mx = 0; for (size_t i = (size_t) FS / 2 + 100; i < M.size(); ++i) mx = std::max (mx, std::fabs (M[i]));
        CHECK (mx < 1e-6f, "Delay MIX general 0%%: sin ecos (%g)", mx);
        auto loud = noise ((size_t) FS * 3, .5f);
        auto wetE = [&] (bool td) { Echology e; e.prepare (FS); e.setAmount (2, 100); e.setGlobal (false, td, 100, 1); auto L = loud, R = loud; runBlocks (e, L, R); double s2 = 0; for (size_t i = (size_t) FS; i < L.size(); ++i) { const double d = L[i] - loud[i]; s2 += d * d; } return 10 * std::log10 (s2 + 1e-30); };
        const double a0 = wetE (false), a1 = wetE (true);
        CHECK (a1 < a0 - 10, "Delay DUCKING total 100%%: ecos %+.1f dB mientras suena la voz", a1 - a0);
    }

    {   // SWEET AIR: realce dinámico sin distorsión
        auto run = [&] (float air, float pres, float mixP, float freq, float amp, bool on = true) { SweetAir a; a.prepare (FS); a.set (on, air, pres, mixP); std::vector<float> L ((size_t) FS * 2), R; for (size_t i = 0; i < L.size(); ++i) L[i] = amp * (float) std::sin (2 * kPi * freq * i / FS); R = L; auto L0 = L; runBlocks (a, L, R); return std::make_pair (L0, L); };
        auto gainDb = [&] (const std::pair<std::vector<float>, std::vector<float>>& r) { double a = 0, b = 0; for (size_t i = (size_t) FS; i < r.first.size(); ++i) { a += (double) r.first[i] * r.first[i]; b += (double) r.second[i] * r.second[i]; } return 10 * std::log10 (b / a); };
        { auto r = run (0, 0, 100, 3000, 0.1f); double d = 0; for (size_t i = 0; i < r.first.size(); ++i) d = std::max (d, (double) std::fabs (r.first[i] - r.second[i])); CHECK (d == 0, "Sweet Air AIR y PRESENCE a 0: intacto (dif %g)", d); }
        { auto r = run (100, 100, 100, 3000, 0.1f, false); double d = 0; for (size_t i = 0; i < r.first.size(); ++i) d = std::max (d, (double) std::fabs (r.first[i] - r.second[i])); CHECK (d == 0, "Sweet Air apagado: intacto (dif %g)", d); }
        const double qA = gainDb (run (100, 0, 100, 12000, 0.003f)), lA = gainDb (run (100, 0, 100, 12000, 0.3f));
        CHECK (qA > 5 && qA > lA + 4, "Sweet Air AIR dinámico en 12 kHz: detalle suave %+.1f dB, nivel fuerte %+.1f dB", qA, lA);
        const double qP = gainDb (run (0, 100, 100, 3200, 0.004f)), lP = gainDb (run (0, 100, 100, 3200, 0.3f));
        CHECK (qP > 4 && qP > lP + 3, "Sweet Air PRESENCE dinámico en 3,2 kHz: suave %+.1f dB, fuerte %+.1f dB", qP, lP);
        const double low = gainDb (run (100, 100, 100, 200, 0.1f)); CHECK (std::fabs (low) < 0.3, "Sweet Air no toca los graves (200 Hz %+.2f dB)", low);
        // sin armónicos: un seno de 3 kHz fuerte sale sin 2.º ni 3.º armónico
        auto gz = [&] (const std::vector<float>& x, double f) { double s1 = 0, s2 = 0; const double w = 2 * kPi * f / FS, cw = 2 * std::cos (w); for (size_t i = (size_t) FS; i < x.size(); ++i) { const double s0 = x[i] + cw * s1 - s2; s2 = s1; s1 = s0; } return std::sqrt (s1 * s1 + s2 * s2 - cw * s1 * s2); };
        { auto r = run (100, 100, 100, 3000, 0.25f); const double f1 = gz (r.second, 3000), h2 = gz (r.second, 6000), h3 = gz (r.second, 9000); const double t = 20 * std::log10 (std::max (h2, h3) / f1);
          CHECK (t < -90, "Sweet Air sin armónicos añadidos (2.º/3.º: %.0f dB)", t); }
        { SweetAir a; a.prepare (FS); a.set (true, 100, 100, 100); auto n = noise ((size_t) FS * 4, 0.7f), N2 = n; runBlocks (a, n, N2); float m = 0; bool fin = true; for (auto v : n) { m = std::max (m, std::fabs (v)); fin &= std::isfinite (v); } CHECK (fin && m < 2.f, "Sweet Air estable con ruido fuerte (pico %.2f)", m); }
    }
    // ---------- SMOOTH (supresor de resonancias)
    {
        auto gzS = [] (const std::vector<float>& x, size_t a, size_t b, double f) { double s1 = 0, s2 = 0, c = 2 * std::cos (2 * kPi * f / FS); for (size_t i = a; i < b; ++i) { double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; } return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2); };
        auto voice = [] (bool res) { std::vector<float> x ((size_t) FS * 3); double ph = 0; for (auto& v : x) { ph += 2 * kPi * 200 / FS; double a = 0; for (int h = 1; h <= 60; ++h) a += (h == 15 && res ? 4.0 : 1.0) / h * std::sin (h * ph); v = (float) (a * 0.1); } return x; };
        struct Cfg { float dep = 70, shp = 50, sel = 50, lo = 1000, hi = 12000; bool hard = false, delta = false; float mix = 100; bool on = true; };
        auto runS = [&] (std::vector<float> x, Cfg c) { ResoSmooth s; s.prepare (FS); s.set (c.on, c.dep, c.shp, c.sel, c.lo, c.hi, c.hard, c.delta, c.mix); auto R = x; runBlocks (s, x, R); return x; };
        const size_t D = (size_t) ResoSmooth::latency(), a0 = (size_t) FS, a1 = (size_t) FS * 2;
        auto dd = [&] (const std::vector<float>& in, const std::vector<float>& out, double f) { return 20 * std::log10 (gzS (out, a0 + D, a1 + D, f) / gzS (in, a0, a1, f)); };
        {
            const auto x = voice (true); const auto y = runS (x, {});
            const double r = dd (x, y, 3000), n1 = dd (x, y, 1000), n5 = dd (x, y, 5000), n8 = dd (x, y, 8000);
            CHECK (r < -5 && std::fabs (n1) < 0.3 && std::fabs (n5) < 0.3 && std::fabs (n8) < 0.3, "SMOOTH 70%%: resonancia de +12 dB en 3 kHz %+.1f dB · 1k %+.2f · 5k %+.2f · 8k %+.2f", r, n1, n5, n8);
            Cfg h; h.dep = 100; const auto y2 = runS (x, h); const double r2 = dd (x, y2, 3000);
            CHECK (r2 < r - 2, "SMOOTH DEPTH 100%% baja más (%.1f vs %.1f dB)", r2, r);
            Cfg sp; sp.shp = 90; const auto y3 = runS (x, sp); const double r3 = dd (x, y3, 3000), v3 = std::max (std::fabs (dd (x, y3, 2800)), std::fabs (dd (x, y3, 3200)));
            CHECK (r3 < -8 && v3 < 0.5, "SMOOTH SHARPNESS 90: resonancia %+.1f dB, armónicos vecinos ≤ %.2f dB", r3, v3);
            Cfg rg; rg.lo = 5000; const auto y4 = runS (x, rg); const double r4 = dd (x, y4, 3000);
            CHECK (std::fabs (r4) < 0.5, "SMOOTH fuera del rango LOW–HIGH no toca (%+.2f dB)", r4);
        }
        {
            const auto x = voice (false); const auto y = runS (x, {}); double worst = 0; for (int h = 5; h <= 55; ++h) worst = std::max (worst, std::fabs (dd (x, y, 200.0 * h)));
            CHECK (worst < 0.5, "SMOOTH con voz sin resonancias: armónicos 1–11 kHz casi intactos (peor %.2f dB)", worst);
            const auto n = noise ((size_t) FS * 3, 0.1f); const auto m = runS (n, {}); double e1 = 0, e2 = 0; for (size_t i = a0; i < a1; ++i) { e1 += (double) n[i] * n[i]; e2 += (double) m[i + D] * m[i + D]; }
            CHECK (std::fabs (10 * std::log10 (e2 / e1)) < 0.3, "SMOOTH con ruido plano: nivel %+.2f dB", 10 * std::log10 (e2 / e1));
        }
        {
            const auto x = voice (true); Cfg z; z.dep = 0; const auto y = runS (x, z); double d = 0; for (size_t i = D; i < x.size(); ++i) d = std::max (d, (double) std::fabs (y[i] - x[i - D]));
            Cfg off; off.on = false; const auto y2 = runS (x, off); double d2 = 0; for (size_t i = D; i < x.size(); ++i) d2 = std::max (d2, (double) std::fabs (y2[i] - x[i - D]));
            CHECK (d == 0 && d2 == 0, "SMOOTH DEPTH 0 / apagado = señal retrasada exacta (dif %g / %g)", d, d2);
            Cfg dl; dl.delta = true; const auto yd = runS (x, dl), yw = runS (x, {}); double e = 0; for (size_t i = (size_t) FS * 3 / 2; i < x.size(); ++i) e = std::max (e, (double) std::fabs (yd[i] - (x[i - D] - yw[i])));
            CHECK (e < 1e-4, "SMOOTH DELTA = original − procesada (dif %g)", e);
            Cfg mx; mx.mix = 50; const auto ym = runS (x, mx); const double rm = dd (x, ym, 3000), rf = dd (x, yw, 3000);
            CHECK (rm > rf + 1 && rm < -0.5, "SMOOTH MIX 50%%: menos reducción (%.1f vs %.1f dB)", rm, rf);
            const auto big = noise ((size_t) FS * 2, 0.9f); Cfg hh; hh.dep = 100; hh.hard = true; hh.sel = 0; const auto yb = runS (big, hh); bool fin = true; float pk = 0; for (auto v : yb) { fin &= std::isfinite (v); pk = std::max (pk, std::fabs (v)); }
            CHECK (fin && pk < 6, "SMOOTH estable con ruido fuerte (pico %.2f)", pk);
        }
    }
    // ---------- GLASS (compresor transparente)
    {
        const double syl = 1 / 3.3, phr = 12 * syl, cyc = 2 * phr + 1.5; const int cyN = 4; const size_t T = (size_t) (FS * cyc * cyN);
        std::vector<float> x (T); { std::mt19937 r (7); std::uniform_real_distribution<float> u (-1, 1); double ph = 0; float lp = 0;
            for (size_t i = 0; i < T; ++i) { const double t = i / FS, c = std::fmod (t, cyc); const double lvl = c < phr ? 1.0 : (c > phr + 0.5 && c < 2 * phr + 0.5) ? 0.125 : 0.0;
                const double s = std::pow (std::sin (kPi * std::fmod (c, syl) / syl), 2) * (0.6 + 0.4 * std::sin (t * 2.3)); ph += 190 * (1 + 0.03 * std::sin (t * 5)) / FS; ph -= std::floor (ph); lp += (u (r) - lp) * 0.2f;
                double v = 0; for (int h = 1; h <= 40; ++h) v += std::sin (2 * kPi * h * ph) / h * (h > 2 && h < 6 ? 1.6 : 1.0);
                x[i] = (float) ((0.55 * v + 0.2 * lp) * s * lvl * 0.5 + 0.0008 * u (r) + 0.003 * std::sin (2 * kPi * 15000 * t)); } }
        auto rd = [] (const std::vector<float>& a, size_t o, size_t n) { double e = 0; for (size_t i = o; i < o + n; ++i) e += (double) a[i] * a[i]; return 10 * std::log10 (e / (double) n + 1e-30); };
        struct M { double fs, pump, breath; };
        auto measure = [&] (const std::vector<float>& L, size_t D) {
            const int c = 3; const size_t a = (size_t) (c * cyc * FS);
            const double fsd = rd (L, a + D, (size_t) (phr * FS)) - rd (L, a + (size_t) ((phr + 0.5) * FS) + D, (size_t) (phr * FS));
            auto tone = [&] (size_t a0, size_t n) { double s1 = 0, s2 = 0, cc = 2 * std::cos (2 * kPi * 15000 / FS); for (size_t i = a0; i < a0 + n; ++i) { double q = L[i] + cc * s1 - s2; s2 = s1; s1 = q; } return 20 * std::log10 (std::sqrt (s1 * s1 + s2 * s2 - cc * s1 * s2) + 1e-20); };
            std::vector<double> tl; for (int k = 0; k < 16; ++k) tl.push_back (tone ((size_t) ((c * cyc + 1.0 + k * 0.15) * FS) + D, (size_t) (0.15 * FS)));
            double acc = 0; for (size_t k = 1; k < tl.size(); ++k) acc += (tl[k] - tl[k - 1]) * (tl[k] - tl[k - 1]);
            const size_t p0 = (size_t) ((2 * cyc + 2 * phr + 0.5 + 0.08) * FS); const double br = rd (L, p0 + D + (size_t) (0.6 * FS), (size_t) (0.25 * FS)) - rd (L, p0 + D, (size_t) (0.25 * FS));
            return M { fsd, std::sqrt (acc / (tl.size() - 1)), br }; };
        auto runG = [&] (float sq, float gain, float mix, bool on = true) { Glass g; g.prepare (FS); g.set (on, sq, gain, mix); auto L = x, R = x; runBlocks (g, L, R, 256); return L; };
        const size_t D = (size_t) Glass::latencyFor (FS);
        const auto in = measure (x, 0), g100 = measure (runG (100, 0, 100), D);
        DualComp dc; dc.prepare (FS); dc.setAmount (100); auto Ld = x, Rd = x; runBlocks (dc, Ld, Rd, 256); const auto d100 = measure (Ld, 0);
        CHECK (in.fs - g100.fs > 9, "GLASS 100%%: comprime fuerte (frase fuerte−suave %.1f dB → %.1f dB)", in.fs, g100.fs);
        CHECK (g100.pump < 1.5 && g100.pump * 2 < d100.pump, "GLASS 100%% sin bombeo: %.2f dB (Dual Comp 100%%: %.2f dB · sin proceso %.2f)", g100.pump, d100.pump, in.pump);
        CHECK (std::fabs (g100.breath) < 0.2, "GLASS 100%% no respira en las pausas (ruido %+.2f dB)", g100.breath);
        { const auto y = runG (0, 6, 100); double d = 0; for (size_t i = D; i < T; ++i) d = std::max (d, (double) std::fabs (y[i] - x[i - D])); const auto y2 = runG (60, 0, 100, false); double d2 = 0; for (size_t i = D; i < T; ++i) d2 = std::max (d2, (double) std::fabs (y2[i] - x[i - D]));
          CHECK (d == 0 && d2 == 0, "GLASS SQUEEZE 0 / apagado = señal retrasada %d muestras exacta (dif %g / %g)", (int) D, d, d2); }
        { const auto a = runG (60, 6, 100), b = runG (60, 0, 100); const double gd = rd (a, (size_t) (FS * 3), T - D - (size_t) (FS * 3)) - rd (b, (size_t) (FS * 3), T - D - (size_t) (FS * 3)); CHECK (std::fabs (gd - 6) < 0.05, "GLASS GAIN +6 dB → %+.2f dB", gd); }
        { std::vector<float> s0 ((size_t) FS * 3); for (size_t i = 0; i < s0.size(); ++i) s0[i] = (float) (0.5 * std::sin (2 * kPi * 1000 * i / FS)); Glass g; g.prepare (FS); g.set (true, 100, 0, 100); auto L = s0, R = s0; runBlocks (g, L, R, 256);
          auto gz = [&] (double f) { double s1 = 0, s2 = 0, cc = 2 * std::cos (2 * kPi * f / FS); for (size_t i = (size_t) FS * 2; i < (size_t) FS * 3; ++i) { double q = L[i] + cc * s1 - s2; s2 = s1; s1 = q; } return std::sqrt (s1 * s1 + s2 * s2 - cc * s1 * s2); };
          double f1 = gz (1000), h = 0; for (int k = 2; k <= 5; ++k) h += std::pow (gz (1000.0 * k), 2); const double thd = 10 * std::log10 (h / (f1 * f1)); CHECK (thd < -90, "GLASS 100%% sin distorsión (THD %.0f dB)", thd); }
        { const auto y = runG (100, 24, 100); bool fin = true; for (auto v : y) fin &= std::isfinite (v); CHECK (fin, "GLASS estable con todo al máximo (%s)", fin ? "ok" : "no"); }
    }
    // ---------- medidor DS de SILK: marca lo que baja de verdad la S
    {
        auto runDS = [&] (int mode, float amt, float mix, float body) {
            std::mt19937 r (4); std::uniform_real_distribution<float> u (-1, 1); Biquad h1, h2; h1.c = makeBiquad (BqType::HighPass, 4500, FS, 0.7, 0); h2.c = makeBiquad (BqType::LowPass, 11000, FS, 0.7, 0);
            const size_t T = (size_t) FS * 6; std::vector<float> x (T); std::vector<char> isS (T); double ph = 0;
            for (size_t i = 0; i < T; ++i) { const double t = i / FS, c = std::fmod (t, 0.6); const bool s = c > 0.35 && c < 0.5; ph += 200 / FS; ph -= std::floor (ph);
                double v = 0; for (int k = 1; k < 25; ++k) v += std::sin (2 * kPi * k * ph) / k; const float sv = h2.process (h1.process (u (r))) * 0.3f;
                x[i] = (float) (s ? sv + v * 0.15 * body : v * 0.15 * (c < 0.3 ? 1 : 0)); isS[i] = s && c > 0.39 && c < 0.48; }
            Silk k; k.prepare (FS); k.setMode (mode); k.setAmount (amt); k.setMix (mix); k.setFreq (5000); k.setOn (true);
            auto L = x, R = x; std::vector<double> reads;
            for (size_t o = 0; o < T; o += 256) { const int n = (int) std::min<size_t> (256, T - o); k.process (L.data() + o, R.data() + o, n); if (o > (size_t) FS && isS[o]) reads.push_back (k.getRealGR()); }
            std::sort (reads.begin(), reads.end());
            Biquad a1, a2, b1, b2; for (auto* b : { &a1, &a2, &b1, &b2 }) b->c = makeBiquad (BqType::HighPass, 3500, FS, 0.7071, 0);
            double ei = 0, eo = 0; for (size_t i = 0; i < T; ++i) { const float hi = a2.process (a1.process (x[i])), ho = b2.process (b1.process (L[i])); if (i > (size_t) FS && isS[i]) { ei += hi * hi; eo += ho * ho; } }
            return std::make_pair (reads[reads.size() / 2], 10 * std::log10 (ei / eo)); };
        for (float mx : { 70.f, 50.f, 25.f }) { const auto p = runDS (1, 50, mx, 0); const double th = -20 * std::log10 (mx / 100); CHECK (std::fabs (p.first - th) < 0.2, "Medidor DS en MUTE con MIX S %.0f%%: %.2f dB (exacto %.2f)", mx, p.first, th); }
        double worst = 0; for (float a : { 30.f, 60.f, 100.f }) for (float b : { 0.f, 1.f }) { const auto p = runDS (0, a, 50, b); worst = std::max (worst, std::fabs (p.first - p.second)); }
        CHECK (worst < 0.5, "Medidor DS en DINÁMICO = reducción real de la S (peor diferencia %.2f dB)", worst);
    }
    // ---------- SMACK!! (bombo / redoblante)
    {
        auto drum = [&] (int dr) { const bool snare = dr == 1; std::vector<float> x ((size_t) FS * 4); std::mt19937 r (2); std::uniform_real_distribution<float> u (-1, 1); Biquad bp; bp.c = makeBiquad (BqType::BandPass, 4000, FS, 0.8, 0);
            for (int k = 0; k < 8; ++k) { const size_t o = (size_t) (k * 0.5 * FS); double ph = 0; for (size_t i = 0; i < (size_t) (FS * 0.45) && o + i < x.size(); ++i) { const double t = i / FS;
                if (dr == 2) { const double f = 95 + 25 * std::exp (-t * 12); ph += 2 * kPi * f / FS; x[o + i] += (float) (0.4 * std::sin (ph) * std::exp (-t * 4) + 0.12 * bp.process (u (r)) * std::exp (-t * 60)); }
                else if (! snare) { const double f = 50 + 60 * std::exp (-t * 30); ph += 2 * kPi * f / FS; x[o + i] += (float) (0.5 * std::sin (ph) * std::exp (-t * 7) + 0.15 * u (r) * std::exp (-t * 400)); }
                else { ph += 2 * kPi * 190 / FS; x[o + i] += (float) (0.25 * std::sin (ph) * std::exp (-t * 18) + 0.25 * bp.process (u (r)) * std::exp (-t * 14) + 0.1 * u (r) * std::exp (-t * 25)); } } }
            return x; };
        auto band = [&] (const std::vector<float>& x, double lo, double hi, double t0, double t1) { Biquad a, b; a.c = makeBiquad (BqType::HighPass, lo, FS, 0.7, 0); b.c = makeBiquad (BqType::LowPass, hi, FS, 0.7, 0); double e = 0; int n = 0;
            for (size_t i = 0; i < x.size(); ++i) { const float y = b.process (a.process (x[i])); const double t = std::fmod (i / FS, 0.5); if (i > (size_t) FS && t >= t0 && t < t1) { e += (double) y * y; ++n; } } return 10 * std::log10 (e / n + 1e-30); };
        auto runS = [&] (const std::vector<float>& x, int sn, float p, float b, float c, float su, float sm, float mix = 100, bool on = true) { Smack s; s.prepare (FS); s.set (on, sn, p, b, c, su, sm, 0, mix); auto L = x, R = x; runBlocks (s, L, R, 256); return L; };
        for (int sn = 0; sn < 3; ++sn)
        {
            const auto x = drum (sn); const char* nm = sn == 2 ? "toms" : sn ? "redoblante" : "bombo"; const double bl = sn == 2 ? 75 : sn ? 150 : 40, bh = sn == 2 ? 135 : sn ? 260 : 75;
            { const auto z = runS (x, sn, 0, 0, 0, 0, 0), zo = runS (x, sn, 80, 80, 80, 50, 80, 100, false), zm = runS (x, sn, 80, 80, 80, 50, 80, 0); double d = 0; for (size_t i = 0; i < x.size(); ++i) d = std::max ({ d, (double) std::fabs (z[i] - x[i]), (double) std::fabs (zo[i] - x[i]), (double) std::fabs (zm[i] - x[i]) });
              CHECK (d == 0, "SMACK %s: todo en 0 / apagado / MIX 0 = intacto (dif %g)", nm, d); }
            { const auto P = runS (x, sn, 100, 0, 0, 0, 0); const double at = band (P, 20, 20000, 0, 0.008) - band (x, 20, 20000, 0, 0.008), tl = band (P, 20, 20000, 0.1, 0.3) - band (x, 20, 20000, 0.1, 0.3);
              CHECK (at > 9 && std::fabs (tl) < 0.5, "SMACK %s PUNCH: ataque %+.1f dB, cola %+.1f dB", nm, at, tl); }
            { const auto B = runS (x, sn, 0, 100, 0, 0, 0); const double bd = band (B, bl, bh, 0, 0.3) - band (x, bl, bh, 0, 0.3); CHECK (bd > 5, "SMACK %s BODY: %+.1f dB en %.0f–%.0f Hz", nm, bd, bl, bh); }
            { const auto C = runS (x, sn, 0, 0, 100, 0, 0); const double ca = band (C, 2000, 7000, 0, 0.015) - band (x, 2000, 7000, 0, 0.015); CHECK (ca > 6, "SMACK %s CRACK: %+.1f dB en el ataque", nm, ca); }
            { const auto Sm = runS (x, sn, 0, 0, 0, -100, 0), Sp = runS (x, sn, 0, 0, 0, 100, 0); const double a = band (Sm, 20, 20000, 0.1, 0.3) - band (x, 20, 20000, 0.1, 0.3), b = band (Sp, 20, 20000, 0.1, 0.3) - band (x, 20, 20000, 0.1, 0.3);
              CHECK (a < -4 && b > 4, "SMACK %s SUSTAIN: −100 → cola %+.1f dB · +100 → %+.1f dB", nm, a, b); }
            { const auto M = runS (x, sn, 0, 0, 0, 0, 100); double ex = 0, em = 0, px = 0, pm = 0; for (size_t i = (size_t) FS; i < x.size(); ++i) { ex += (double) x[i] * x[i]; em += (double) M[i] * M[i]; px = std::max (px, (double) std::fabs (x[i])); pm = std::max (pm, (double) std::fabs (M[i])); }
              const double cr = (20 * std::log10 (pm) - 10 * std::log10 (em)) - (20 * std::log10 (px) - 10 * std::log10 (ex)); CHECK (cr < -0.8 && 10 * std::log10 (em / ex) > 3, "SMACK %s SMASH: más denso (cresta %+.1f dB, nivel %+.1f dB)", nm, cr, 10 * std::log10 (em / ex)); }
            { const auto Y = runS (x, sn, 100, 100, 100, 100, 100); bool fin = true; float pk = 0; for (auto v : Y) { fin &= std::isfinite (v); pk = std::max (pk, std::fabs (v)); } CHECK (fin && pk < 8, "SMACK %s estable con todo al máximo (pico %.2f)", nm, pk); }
        }
    }
    // ---------- SPACE: motor algorítmico nuevo
    {
        auto ir = [&] (const TSShape& X, double secs, std::vector<float>& L, std::vector<float>& R) { const size_t T = (size_t) (FS * secs); SpaceVerb v; v.prepare (FS, 512); v.set (X); std::vector<float> in (T, 0.f); in[0] = 1; L.assign (T, 0.f); R.assign (T, 0.f);
            for (size_t o = 0; o < T; o += 512) v.process (in.data() + o, L.data() + o, R.data() + o, (int) std::min<size_t> (512, T - o)); };
        auto rt60 = [&] (std::vector<float> x, double f0, double f1) { Biquad a, b, c, d; a.c = makeBiquad (BqType::HighPass, f0, FS, 0.7071, 0); b.c = a.c; c.c = makeBiquad (BqType::LowPass, f1, FS, 0.7071, 0); d.c = c.c; for (auto& v : x) v = d.process (c.process (b.process (a.process (v))));
            std::vector<double> e (x.size()); double s2 = 0; for (size_t i = x.size(); i-- > 0;) { s2 += (double) x[i] * x[i]; e[i] = s2; } size_t i5 = 0, i25 = 0; for (size_t i = 0; i < e.size(); ++i) { const double db = 10 * std::log10 (e[i] / e[0] + 1e-30); if (! i5 && db < -5) i5 = i; if (db < -25) { i25 = i; break; } } return 3.0 * (double) (i25 - i5) / FS; };
        const char* nm[3] = { "ROOM", "PLATE", "HALL" };
        for (int s = 0; s < 3; ++s)
        {
            TSShape X; for (int q = 0; q < 3; ++q) X.w[q] = q == s ? 1 : 0; std::vector<float> L, R, oL, oR; ir (X, s == 2 ? 9 : 5, L, R); tsImpulse (FS, X, oL, oR);
            double e = 0; for (size_t i = 0; i < L.size(); ++i) e += (double) L[i] * L[i] + (double) R[i] * R[i];
            const double rN = rt60 (L, 700, 1400), rO = rt60 (oL, 700, 1400), hN = rt60 (L, 4000, 8000);
            CHECK (std::fabs (10 * std::log10 (e / 2)) < 0.7 && std::fabs (rN / rO - 1) < 0.1 && hN < rN * 0.95, "SPACE nuevo %s: nivel %+.2f dB vs el anterior · decay medios %.2f s (anterior %.2f) · agudos %.2f s (mueren antes)", nm[s], 10 * std::log10 (e / 2), rN, rO, hN);
            double c = 0, a2 = 0, b2 = 0; for (size_t i = (size_t) (0.08 * FS); i < (size_t) (0.6 * tsSpaces()[s].rt * FS + 0.1 * FS); ++i) { c += (double) L[i] * R[i]; a2 += (double) L[i] * L[i]; b2 += (double) R[i] * R[i]; }
            CHECK (std::fabs (c / std::sqrt (a2 * b2)) < 0.25, "SPACE nuevo %s: estéreo decorrelado (correlación L/R %+.2f)", nm[s], c / std::sqrt (a2 * b2));
        }
        for (double k : { 0.4, 2.2 }) for (double sz : { 0.6, 1.8 }) { TSShape X; X.k = k; X.size = sz; std::vector<float> L, R; ir (X, 14, L, R); double e = 0; for (size_t i = 0; i < L.size(); ++i) e += (double) L[i] * L[i] + (double) R[i] * R[i];
            CHECK (std::fabs (10 * std::log10 (e / 2)) < 1.0, "SPACE nuevo: mismo nivel con DECAY %.1f / SIZE %.0f%% (%+.2f dB)", k, sz * 100, 10 * std::log10 (e / 2)); }
        { TSShape X; X.k = 2.5; X.size = 2; for (int q = 0; q < 3; ++q) { X.dk[q] = 4; X.sz[q] = 2; X.pre[q] = 0.2; } X.lo = 4; X.hi = 4; X.er = 2; X.dist = 1; const size_t T = (size_t) FS * 8; SpaceVerb v; v.prepare (FS, 512); v.set (X);
          std::mt19937 r (3); std::uniform_real_distribution<float> u (-1, 1); std::vector<float> in (T), L (T), R (T); for (auto& q : in) q = u (r) * 0.5f; for (size_t o = 0; o < T; o += 512) v.process (in.data() + o, L.data() + o, R.data() + o, 512);
          bool fin = true; float pk = 0; for (size_t i = 0; i < T; ++i) { fin &= std::isfinite (L[i]) && std::isfinite (R[i]); pk = std::max ({ pk, std::fabs (L[i]), std::fabs (R[i]) }); }
          CHECK (fin && pk < 4, "SPACE nuevo estable con todo al extremo (pico %.2f)", pk);
          std::vector<float> z (T, 0.f), zl (T), zr (T); SpaceVerb v2; v2.prepare (FS, 512); v2.set (X); for (size_t o = 0; o < T; o += 512) v2.process (z.data() + o, zl.data() + o, zr.data() + o, 512); float m = 0; for (size_t i = 0; i < T; ++i) m = std::max (m, std::fabs (zl[i]));
          CHECK (m < 1e-12f, "SPACE nuevo: silencio entra, silencio sale (%.1e)", m); }
    }
    // ---------- DIMENSION X (AcDelay3 + ACEngine 1 a 1 H-Delay Stereo)
    {
        // 1) Estéreo verdadero: impulso solo en L NO se filtra a R
        {
            AcDelay3 d; d.prepare (FS, 256);
            ac::UnitParams u; u.on = true; u.mode = ac::Mode::Stereo; u.timeL = u.timeR = 0.2f; u.feedback = 0.f; u.mix = 100.f;
            ac::UnitParams off; off.on = false;
            d.setUnit (0, u); d.setUnit (1, off); d.setUnit (2, off);
            d.setGlobal (false, false, 0.f, 100.f, true);
            std::vector<float> L ((size_t) (FS * 0.5), 0.f), R ((size_t) (FS * 0.5), 0.f);
            L[10] = 1.f;
            runBlocks (d, L, R, 256);
            const size_t at = 10 + (size_t) (FS * 0.2);
            float pL = 0, pR = 0; for (size_t i = at - 50; i < at + 50; ++i) { pL = std::max (pL, std::fabs (L[i])); pR = std::max (pR, std::fabs (R[i])); }
            CHECK (pL > 0.5f && pR < 1e-6f, "DIMENSION X STEREO verdadero: L→L (%.3f), R limpio (%.1e)", pL, pR);
        }
        // 2) Seguridad en pistas mono (R == nullptr): cero crash y eco exacto
        {
            AcDelay3 d; d.prepare (FS, 256);
            ac::UnitParams u; u.on = true; u.mode = ac::Mode::Stereo; u.timeL = u.timeR = 0.15f; u.feedback = 30.f; u.mix = 100.f;
            ac::UnitParams off; off.on = false;
            d.setUnit (0, u); d.setUnit (1, off); d.setUnit (2, off);
            d.setGlobal (false, true, 50.f, 100.f, true);
            std::vector<float> L ((size_t) (FS * 0.5), 0.f); L[10] = 0.8f;
            for (size_t o = 0; o < L.size(); o += 256) d.process (L.data() + o, nullptr, (int) std::min<size_t> (256, L.size() - o));
            const size_t at = 10 + (size_t) (FS * 0.15);
            float pk = 0; for (size_t i = at - 50; i < at + 50; ++i) pk = std::max (pk, std::fabs (L[i]));
            CHECK (pk > 0.25f, "DIMENSION X pista mono (R == nullptr) segura y con eco (%.3f)", pk);
        }
        // 3) Rango H-Delay hasta 3500 ms (prueba a 3,2 s)
        {
            AcDelay3 d; d.prepare (FS, 256);
            ac::UnitParams u; u.on = true; u.mode = ac::Mode::Stereo; u.timeL = u.timeR = 3.2f; u.feedback = 0.f; u.mix = 100.f;
            ac::UnitParams off; off.on = false;
            d.setUnit (0, u); d.setUnit (1, off); d.setUnit (2, off);
            d.setGlobal (false, false, 0.f, 100.f, true);
            std::vector<float> L ((size_t) (FS * 3.5), 0.f), R ((size_t) (FS * 3.5), 0.f);
            L[10] = R[10] = 0.8f;
            runBlocks (d, L, R, 256);
            const size_t at = 10 + (size_t) (FS * 3.2);
            float pk = 0; for (size_t i = at - 50; i < at + 50; ++i) pk = std::max (pk, std::fabs (L[i]));
            CHECK (pk > 0.5f, "DIMENSION X tiempo largo 3200 ms llega exacto (%.3f)", pk);
        }
        // 4) BLUR (DISTANCE): difumina el impulso en el tiempo y su bypass (blurOn=false) lo deja seco
        {
            auto runBlur = [&] (float blurPct, bool blurOn)
            {
                AcDelay3 d; d.prepare (FS, 256);
                ac::UnitParams u; u.on = true; u.mode = ac::Mode::Stereo; u.timeL = u.timeR = 0.1f; u.feedback = 0.f; u.mix = 100.f;
                u.blur = blurPct; u.blurOn = blurOn;
                ac::UnitParams off; off.on = false;
                d.setUnit (0, u); d.setUnit (1, off); d.setUnit (2, off);
                d.setGlobal (false, false, 0.f, 100.f, true);
                std::vector<float> L ((size_t) (FS * 0.4), 0.f), R ((size_t) (FS * 0.4), 0.f);
                L[10] = R[10] = 1.f;
                runBlocks (d, L, R, 256);
                // energía en la cola difuminada 10..60 ms después del pico del eco
                const size_t a0 = 10 + (size_t) (FS * 0.110), a1 = 10 + (size_t) (FS * 0.160);
                double e = 0; for (size_t i = a0; i < a1; ++i) e += (double) L[i] * L[i];
                return std::sqrt (e / (double) (a1 - a0));
            };
            const double b0 = runBlur (0.f, true), b80 = runBlur (80.f, true), bOff = runBlur (80.f, false);
            CHECK (b80 > b0 * 20.0 && b80 > 0.005 && bOff < 1e-6, "DIMENSION X BLUR difumina el eco (0%% %.1e · 80%% %.4f · OFF %.1e)", b0, b80, bOff);
        }
        // 5) Ø L + AUTO PAN nunca se cancelan entre sí
        {
            AcDelay3 d; d.prepare (FS, 256);
            ac::UnitParams u; u.on = true; u.mode = ac::Mode::Stereo; u.timeL = u.timeR = 0.08f; u.feedback = 40.f; u.mix = 100.f;
            u.invL = true; u.panOn = true; u.panDepth = 100.f; u.panRate = 2.5f;
            ac::UnitParams off; off.on = false;
            d.setUnit (0, u); d.setUnit (1, off); d.setUnit (2, off);
            d.setGlobal (false, false, 0.f, 100.f, true);
            std::vector<float> L ((size_t) (FS * 1.0), 0.f), R ((size_t) (FS * 1.0), 0.f);
            for (size_t i = 0; i < (size_t) (FS * 0.25); ++i) L[i] = R[i] = 0.3f * std::sin (2.f * (float) kPi * 300.f * (float) i / (float) FS);
            runBlocks (d, L, R, 256);
            double eL = 0, eR = 0; for (size_t i = (size_t) (FS * 0.3); i < L.size(); ++i) { eL += (double) L[i] * L[i]; eR += (double) R[i] * R[i]; }
            CHECK (eL > 0.1 && eR > 0.1, "DIMENSION X Ø L + AUTO PAN sin cancelación (E_L %.2f, E_R %.2f)", eL, eR);
        }
    }
    std::printf (fails ? "\n%d PRUEBAS FALLARON\n" : "\nTODAS LAS PRUEBAS OK\n", fails);
    return fails ? 1 : 0;
}
