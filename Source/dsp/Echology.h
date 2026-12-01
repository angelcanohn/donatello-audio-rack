// ECHOLOGY — tres delays en paralelo: Slapback (difuso, sin phasing) · Stereo (ping-pong) · Long (estéreo, cada repetición más limpia)
#pragma once
#include "Common.h"

namespace dn {

class Echology
{
public:
    struct Engine { double t, fb, duck, lc0, lc1, hs, mix; };
    static constexpr std::array<Engine, 3> kE {{ { 0.100, 0.00, 3, 80, 200, 2, 0.42 }, { 0.250, 0.25, 6, 100, 300, 3, 0.46 }, { 0.500, 0.35, 12, 120, 400, 4, 0.44 } }};

    void prepare (double sampleRate)
    {
        fs = sampleRate; auto k = [&] (double t) { return onePoleCoef (t, fs); };
        sm = k (0.03); dA = k (0.006); dR = k (0.06); gA = k (0.015); gR = k (0.18);
        N = (int) std::ceil (fs * 2.05) + 8; for (auto& e : buf) for (auto& ch : e) ch.assign ((size_t) N, 0.f);
        xs = 1.f / (float) std::round (fs * 0.04);
        const int apd[2][2] = { { 211, 379 }, { 263, 331 } };
        for (int c = 0; c < 2; ++c) for (int j = 0; j < 2; ++j) { const int d = (int) std::round (apd[c][j] * fs / 48000); ap[c][j].b.assign ((size_t) d, 0.f); ap[c][j].i = 0; }
        for (int e = 0; e < 3; ++e) { D[e] = (int) std::round (kE[e].t * fs); XF[e] = 1; tSec[e] = (float) kE[e].t; }
        reset();
    }
    void reset()
    {
        for (auto& e : buf) for (auto& ch : e) std::fill (ch.begin(), ch.end(), 0.f);
        for (auto& c : ap) for (auto& a : c) std::fill (a.b.begin(), a.b.end(), 0.f);
        for (auto& e : flt) for (auto& b : e) b.reset();
        w = 0; env = 0; v = { 0, 0, 0 }; dg = { 1, 1, 1 }; cv = { -1, -1, -1 };
    }
    void setAmount (int engine, float pct) { tg[(size_t) engine] = clampf (pct / 100.f, 0, 1); }
    void setTime (int engine, float seconds) { tSec[(size_t) engine] = clampf (seconds, 0.02f, 2.0f); }
    void setOn (bool o) { on = o; }
    // LOW CUT / HIGH CUT del usuario sobre los ecos (el directo no se toca; en los extremos no actúan)
    void setCuts (float lcHz, float hcHz)
    {
        if (lcHz != lcF) { lcF = lcHz; const auto c = makeBiquad (BqType::HighPass, std::max (20.f, lcF), fs, 0.7071, 0); ucut[0][0].c = ucut[1][0].c = c; }
        if (hcHz != hcF) { hcF = hcHz; const auto c = makeBiquad (BqType::LowPass, std::min ((double) hcF, fs * 0.45), fs, 0.7071, 0); ucut[0][1].c = ucut[1][1].c = c; }
    }

    void process (float* L, float* R, int n)
    {
        const std::array<float, 3> t = on ? tg : std::array<float, 3> { 0, 0, 0 };
        if (t[0] + t[1] + t[2] <= 0 && v[0] + v[1] + v[2] < 1e-5f) { v = { 0, 0, 0 }; return; }    // las tres a 0 %: intacta
        for (int e = 0; e < 3; ++e)
        {
            const int tt = std::max (1, std::min (N - 4, (int) std::lround (tSec[e] * fs)));
            if (XF[e] >= 1 && tt != D[e]) { NX[e] = tt; XF[e] = 0; }                                // cambio de tiempo: fundido de 40 ms
            const float vb = v[e] + (t[e] - v[e]) * (1 - std::pow (1 - sm, n / 2.f));
            if (std::fabs (vb - cv[e]) > 1e-4f) { const auto& E = kE[e]; const auto hp = makeBiquad (BqType::HighPass, E.lc0 * std::pow (E.lc1 / E.lc0, vb), fs, 0.7071, 0), hs = makeBiquad (BqType::HighShelf, 4500, fs, 0.7071, E.hs * vb);
                for (int j = 0; j < 6; j += 2) { flt[e][j].c = hp; flt[e][j + 1].c = hs; } cv[e] = vb; }
        }
        for (int i = 0; i < n; ++i)
        {
            for (int e = 0; e < 3; ++e) v[e] += (t[e] - v[e]) * sm;
            const float xl = L[i], xr = R ? R[i] : xl, m = 0.5f * (xl + xr);
            const float a = std::max (std::fabs (xl), std::fabs (xr)); env += (a - env) * (a > env ? dA : dR);
            const float lv = 20 * std::log10 (env + 1e-9f), act = lv <= -50 ? 0 : lv >= -24 ? 1 : (lv + 50) / 26;
            float mx[3], fbk[3];
            for (int e = 0; e < 3; ++e)
            {
                mx[e] = (float) kE[e].mix * std::pow (v[e], 1.25f); fbk[e] = (float) kE[e].fb * std::pow (v[e], 0.8f);
                const float td = std::pow (10.f, (float) (-kE[e].duck * v[e] * act / 20)); dg[e] += (td - dg[e]) * (td < dg[e] ? gA : gR);
            }
            auto rd = [&] (const std::vector<float>& b, int e) { const float x = b[(size_t) ((w - D[e] + N) % N)]; return XF[e] >= 1 ? x : x + (b[(size_t) ((w - NX[e] + N) % N)] - x) * XF[e]; };
            auto sat = [] (float x) { return x > 1.5f ? 1.f : x < -1.5f ? -1.f : x - x * x * x / 6.75f; };
            // 1) slapback
            const float s0 = rd (buf[0][0], 0); buf[0][0][(size_t) w] = flt[0][1].process (flt[0][0].process (m));
            // 2) stereo ping-pong
            const float pl = rd (buf[1][0], 1), pr = rd (buf[1][1], 1);
            buf[1][0][(size_t) w] = sat (flt[1][1].process (flt[1][0].process (m)) + fbk[1] * pr); buf[1][1][(size_t) w] = sat (fbk[1] * pl);
            // 3) long estéreo, low cut dentro del lazo
            const float ll = rd (buf[2][0], 2), lr = rd (buf[2][1], 2), hl = flt[2][2].process (ll), hr = flt[2][4].process (lr);
            buf[2][0][(size_t) w] = sat (flt[2][1].process (flt[2][0].process (xl)) + fbk[2] * hl);
            buf[2][1][(size_t) w] = sat (flt[2][5].process (flt[2][3].process (xr)) + fbk[2] * hr);
            w = w + 1 == N ? 0 : w + 1;
            for (int e = 0; e < 3; ++e) if (XF[e] < 1) { XF[e] += xs; if (XF[e] >= 1) { XF[e] = 1; D[e] = NX[e]; } }
            // difusión del slapback (distinta por canal)
            float sl = s0, sr = s0;
            for (auto& A : ap[0]) { const float z = A.b[(size_t) A.i], y = z - 0.42f * sl; A.b[(size_t) A.i] = sl + 0.42f * y; A.i = A.i + 1 == (int) A.b.size() ? 0 : A.i + 1; sl = y; }
            for (auto& A : ap[1]) { const float z = A.b[(size_t) A.i], y = z - 0.42f * sr; A.b[(size_t) A.i] = sr + 0.42f * y; A.i = A.i + 1 == (int) A.b.size() ? 0 : A.i + 1; sr = y; }
            float wl = mx[0] * dg[0] * sl + mx[1] * dg[1] * pl + mx[2] * dg[2] * ll, wr = mx[0] * dg[0] * sr + mx[1] * dg[1] * pr + mx[2] * dg[2] * lr;
            if (lcF > 20.5f) { wl = ucut[0][0].process (wl); wr = ucut[1][0].process (wr); }
            if (hcF < 19900.f) { wl = ucut[0][1].process (wl); wr = ucut[1][1].process (wr); }
            auto lim = [] (float x) { const float a = std::fabs (x); return a <= 0.9f ? x : (x < 0 ? -1.f : 1.f) * (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f)); };
            L[i] = xl + lim (wl); if (R) R[i] = xr + lim (wr);
        }
    }

private:
    struct AP { std::vector<float> b; int i = 0; };
    double fs = 48000; bool on = true; int N = 0, w = 0; float sm, dA, dR, gA, gR, env = 0, xs = 0;
    std::array<float, 3> tg { 0.3f, 0.25f, 0.2f }, v {}, dg { 1, 1, 1 }, cv { -1, -1, -1 }, XF { 1, 1, 1 }, tSec {};
    std::array<int, 3> D {}, NX {};
    std::array<std::array<std::vector<float>, 2>, 3> buf; std::array<std::array<AP, 2>, 2> ap;
    std::array<std::array<Biquad, 6>, 3> flt; std::array<std::array<Biquad, 2>, 2> ucut; float lcF = 20, hcF = 20000;   // por motor: [hp,hs] envío L, [hp] lazo L, [hp,hs] envío R (long), [hp] lazo R
};

} // namespace dn
