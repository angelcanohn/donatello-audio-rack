// SWEET TRICK — truco del Pultec EQP-1A: realce y atenuación simultáneos en graves (100 Hz) y agudos (10 kHz)
//  + LOW CUT / HIGH CUT propios (12/24/48 dB/oct) + EQ paramétrico de 6 bandas (Bell, Low Shelf, High Shelf, Notch).
//  Orden: LOW CUT → truco Pultec (MIX, con compensación de volumen) → bandas → HIGH CUT.
//  Todo se suaviza por bloques de 32 muestras (frecuencia en escala logarítmica): sin clics al mover ni al encender/apagar.
#pragma once
#include "Common.h"

namespace dn {

struct SweetBand { bool on = false; int type = 0; float f = 1000, g = 0, q = 1; };   // type: 0 Bell · 1 Low Shelf · 2 High Shelf · 3 Notch
struct SweetSettings { float amt = 0.5f; bool lcOn = false; float lc = 80; int lcSl = 1; bool hcOn = false; float hc = 16000; int hcSl = 1; std::array<SweetBand, 6> b {}; };

class SweetTrick
{
public:
    static constexpr int kEq = 6;
    static BiquadCoefs bandCoefs (int type, double f, double g, double q, double fs)
    {
        f = std::min (std::max (f, 10.0), fs * 0.49);
        switch (type)
        {
            case 1:  return makeBiquad (BqType::LowShelf, f, fs, std::min (q, 2.0), g);
            case 2:  return makeBiquad (BqType::HighShelf, f, fs, std::min (q, 2.0), g);
            case 3:  return makeBiquad (BqType::Peaking, f, fs, std::max (q, 0.5) * 2.0, g);   // notch: −30 dB, estrecho
            default: return makeBiquad (BqType::Peaking, f, fs, q, g);
        }
    }
    static int cutSections (int sl) { return sl <= 0 ? 1 : sl == 1 ? 2 : 4; }
    static double cutQ (int sections, int k) { const int n = sections * 2; return 1.0 / (2.0 * std::cos (kPi * (2 * k + 1) / (2.0 * n))); }   // Butterworth
    // respuesta total (dB) de unos ajustes: lo que dibuja la gráfica, idéntico al DSP
    static double totalDb (const SweetSettings& S, double f, double fs = 48000)
    {
        double db = responseDb (S.amt, f, fs) + (S.amt > 0 ? compensationStatic (S.amt) : 0.0);
        for (const auto& b : S.b) if (b.on) db += biquadMagDb (bandCoefs (b.type, b.f, b.type == 3 ? -30.0 : b.g, b.q, fs), f, fs);
        if (S.lcOn) { const int n = cutSections (S.lcSl); for (int k = 0; k < n; ++k) db += biquadMagDb (makeBiquad (BqType::HighPass, S.lc, fs, cutQ (n, k), 0), f, fs); }
        if (S.hcOn) { const int n = cutSections (S.hcSl); for (int k = 0; k < n; ++k) db += biquadMagDb (makeBiquad (BqType::LowPass, std::min ((double) S.hc, fs * 0.45), fs, cutQ (n, k), 0), f, fs); }
        return db;
    }
    static double bandDb (const SweetBand& b, double f, double fs = 48000) { return biquadMagDb (bandCoefs (b.type, b.f, b.type == 3 ? -30.0 : b.g, b.q, fs), f, fs); }
    static double compensationStatic (double a)
    {
        static const std::vector<float> T = [] { std::vector<float> t (101); for (int i = 0; i <= 100; ++i) t[(size_t) i] = (float) compensationDb (i / 100.0); return t; }();
        const double x = std::min (std::max (a, 0.0), 1.0) * 100; const int i = std::min (99, (int) x); return T[(size_t) i] + (T[(size_t) i + 1] - T[(size_t) i]) * (x - i);
    }
    void setEq (const SweetSettings& s) { eq = s; }
    // tipo, frecuencia, ganancia máx (dB, ×AMOUNT), Q
    struct Band { BqType t; double f, g, q; };
    static constexpr std::array<Band, 6> kBands {{
        { BqType::LowShelf, 100, 7.0, 0.7071 }, { BqType::Peaking, 55, 2.2, 0.9 }, { BqType::LowShelf, 28, -4.5, 0.7071 },
        { BqType::Peaking, 320, -2.8, 0.75 }, { BqType::Peaking, 10000, 6.0, 0.55 }, { BqType::HighShelf, 14000, -4.5, 0.7071 } }};

    void prepare (double sampleRate) { fs = sampleRate; sm.setTime (0.02, fs); if (compTable.empty()) { compTable.resize (401); for (int i = 0; i <= 400; ++i) compTable[i] = (float) compensationDb (i / 400.0); } reset(); }
    void reset()
    {
        for (auto& ch : f) for (auto& b : ch) b.reset(); sm.v = 0; lastA = -1; byp = on ? 1.f : 0.f;
        for (auto& ch : eqF) for (auto& b : ch) b.reset(); for (auto& ch : cutF) for (auto& b : ch) b.reset();
        for (int k = 0; k < kEq; ++k) { bs[k].fade = 0; bs[k].type = eq.b[(size_t) k].type; bs[k].lf = std::log (eq.b[(size_t) k].f); bs[k].g = eq.b[(size_t) k].g; bs[k].q = eq.b[(size_t) k].q; }
        for (int c = 0; c < 2; ++c) { cs[c].fade = 0; cs[c].sl = c ? eq.hcSl : eq.lcSl; cs[c].lf = std::log (c ? eq.hc : eq.lc); }
    }
    void setAmount (float pct) { target = clampf (pct / 100.f, 0, 1); }
    void setOn (bool o) { on = o; }

    // respuesta (dB) del conjunto a AMOUNT a (0–1), sin compensación
    static double responseDb (double a, double f, double fs = 48000)
    {
        double s = 0; for (auto& b : kBands) s += biquadMagDb (makeBiquad (b.t, b.f, fs, b.q, b.g * a), f, fs); return s;
    }
    // compensación automática de volumen: media ponderada de la curva (30 Hz – 16 kHz), menos peso al sub
    static double compensationDb (double a)
    {
        double sw = 0, sv = 0;
        for (int i = 0; i < 64; ++i) { const double f = 30 * std::pow (16000.0 / 30, i / 63.0); double w = 1; if (f < 120) w = std::pow (f / 120, 1.6); if (f > 2000) w *= 1.5; sw += w; sv += w * responseDb (a, f); }
        return -sv / sw;
    }

    void process (float* L, float* R, int n)
    {
        const float tgt = on ? target : 0.f, bT = on ? 1.f : 0.f;
        bool eqIdle = true; for (int k = 0; k < kEq; ++k) if (bs[k].fade > 1e-4f || (on && eq.b[(size_t) k].on)) eqIdle = false;
        for (int c = 0; c < 2; ++c) if (cs[c].fade > 1e-4f || (on && (c ? eq.hcOn : eq.lcOn))) eqIdle = false;
        if (tgt <= 0 && sm.v < 1e-6f && eqIdle) { sm.v = 0; return; }        // nada activo: señal intacta (no se toca el búfer)
        for (int o = 0; o < n; o += 32)
        {
            const int m = std::min (32, n - o);
            float a = sm.v; for (int i = 0; i < m; ++i) a = sm.next (tgt);
            if (std::fabs (a - lastA) > 1e-5f) updateCoefs (a);
            const int nb = stepEq (bT);
            for (int i = o; i < o + m; ++i)
            {
                float l = L[i], r = R ? R[i] : 0.f;
                for (int k = 0; k < nc[0]; ++k) { l = cutF[0][k].process (l); if (R) r = cutF[1][k].process (r); }
                for (int b = 0; b < 6; ++b) { l = f[0][b].process (l); if (R) r = f[1][b].process (r); }
                l *= comp; r *= comp;
                for (int k = 0; k < nb; ++k) { const int b = act[k]; l = eqF[0][b].process (l); if (R) r = eqF[1][b].process (r); }
                for (int k = 0; k < nc[1]; ++k) { l = cutF[0][4 + k].process (l); if (R) r = cutF[1][4 + k].process (r); }
                L[i] = l; if (R) R[i] = r;
            }
        }
    }

private:
    void updateCoefs (float a)
    {
        for (int b = 0; b < 6; ++b) { const auto c = makeBiquad (kBands[b].t, kBands[b].f, fs, kBands[b].q, kBands[b].g * a); f[0][b].c = c; f[1][b].c = c; }
        const float x = a * 400; const int i = std::min (399, (int) x); comp = (float) dbToGain (a > 0 ? compTable[i] + (compTable[i + 1] - compTable[i]) * (x - i) : 0.0); lastA = a;
    }
    // un paso (32 muestras) del suavizado de bandas y filtros de corte; devuelve cuántas bandas procesar
    int stepEq (float bT)
    {
        const float k = 1.f - std::exp (-32.f / (0.025f * (float) fs));      // ~25 ms
        int nb = 0;
        for (int b = 0; b < kEq; ++b)
        {
            auto& S = bs[b]; const auto& P = eq.b[(size_t) b];
            const bool want = bT > 0.5f && P.on && P.type == S.type;              // al cambiar de tipo: se apaga, cambia y vuelve
            S.fade += ((want ? 1.f : 0.f) - S.fade) * k; if (S.fade < 1e-4f && P.type != S.type) { S.type = P.type; S.lf = std::log (std::max (10.f, P.f)); S.q = P.q; eqF[0][b].reset(); eqF[1][b].reset(); }
            if (S.fade < 1e-4f && ! want) { S.fade = 0; continue; }
            S.lf += (std::log (std::max (10.f, P.f)) - S.lf) * k; S.g += (P.g - S.g) * k; S.q += (P.q - S.q) * k;
            const auto c = bandCoefs (S.type, std::exp (S.lf), (S.type == 3 ? -30.0 : S.g) * S.fade, S.q, fs); eqF[0][b].c = c; eqF[1][b].c = c; act[nb++] = b;
        }
        for (int c = 0; c < 2; ++c)
        {
            auto& S = cs[c]; const bool onC = c ? eq.hcOn : eq.lcOn; const int sl = c ? eq.hcSl : eq.lcSl; const float fT = c ? eq.hc : eq.lc;
            const bool want = bT > 0.5f && onC && sl == S.sl;
            S.fade += ((want ? 1.f : 0.f) - S.fade) * k; if (S.fade < 1e-4f && sl != S.sl) { S.sl = sl; for (auto& ch : cutF) for (int j = 0; j < 4; ++j) ch[(size_t) (c * 4 + j)].reset(); }
            if (S.fade < 1e-4f && ! want) { S.fade = 0; nc[c] = 0; continue; }
            S.lf += (std::log (std::max (10.f, fT)) - S.lf) * k;
            // apagado = frecuencia de corte llevada fuera del audio (10 Hz / ~fs·0,49) y entonces se deja de procesar
            const double edge = c ? std::log (fs * 0.49) : std::log (10.0), lf = edge + ((double) S.lf - edge) * S.fade;
            const int ns = cutSections (S.sl); nc[c] = ns;
            for (int j = 0; j < ns; ++j) { const auto cc = makeBiquad (c ? BqType::LowPass : BqType::HighPass, std::min (std::exp (lf), fs * 0.49), fs, cutQ (ns, j), 0); cutF[0][(size_t) (c * 4 + j)].c = cc; cutF[1][(size_t) (c * 4 + j)].c = cc; }
        }
        return nb;
    }
    struct BandState { float fade = 0, lf = 6.9f, g = 0, q = 1; int type = 0; };
    struct CutState { float fade = 0, lf = 4.4f; int sl = 1; };
    SweetSettings eq; BandState bs[kEq]; CutState cs[2]; int act[kEq] {}, nc[2] {}; float byp = 1;
    std::array<std::array<Biquad, kEq>, 2> eqF; std::array<std::array<Biquad, 8>, 2> cutF;
    double fs = 48000; Smooth sm; float target = 0.5f, lastA = -1, comp = 1; bool on = true;
    std::array<std::array<Biquad, 6>, 2> f; std::vector<float> compTable;
};

} // namespace dn
