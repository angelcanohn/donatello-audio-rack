// AC DELAY — tres unidades de delay idénticas (SLAPBACK · STEREO · LONG), cada una completa al estilo H-Delay.
// Cada unidad: tiempos L y R independientes, modos MONO / PING PONG / DUAL, inversión de fase por lado,
// feedback, ANALOG 0..4, LO-FI, filtros en el lazo, modulación, AUTO PAN, ducking, envío a reverb y mezcla.
// Compartido entre las tres: un solo reverb (ROOM / PLATE / HALL), DRY, WET y OUTPUT.
// Sin dependencias de JUCE: se prueba fuera del plugin.
#pragma once
#include "Common.h"
#include <array>
#include <vector>
#include <cmath>

namespace ac {

using dn::clampf; using dn::Biquad; using dn::BqType; using dn::makeBiquad;
using dn::onePoleCoef; using dn::kPi;

constexpr int   kUnits   = 3;
constexpr double kMaxTime = 2.2;     // segundos: 2 compases a 60 BPM entran de sobra
constexpr double kModMaxMs = 6.0;    // desplazamiento máximo del cabezal

// ---------------------------------------------------------------- divisiones
// El menú de tiempos, de más corto a más largo. El valor es en negras (1 = una negra).
struct Div { const char* name; double beats; };
inline const std::array<Div, 17>& divs()
{
    static const std::array<Div, 17> D {{
        { "1/64T", 1.0 / 24 }, { "1/64",  1.0 / 16 }, { "1/32T", 1.0 / 12 }, { "1/32",  1.0 / 8  },
        { "1/16T", 1.0 / 6  }, { "1/16",  0.25     }, { "1/16D", 0.375    }, { "1/8T",  1.0 / 3  },
        { "1/8",   0.5      }, { "1/8D",  0.75     }, { "1/4T",  2.0 / 3  }, { "1/4",   1.0      },
        { "1/4D",  1.5      }, { "1/2",   2.0      }, { "1/2D",  3.0      }, { "1 Bar", 4.0      },
        { "2 Bar", 8.0      } }};
    return D;
}
inline double divSeconds (int idx, double bpm)
{
    const auto& D = divs(); const int i = idx < 0 ? 0 : (idx >= (int) D.size() ? (int) D.size() - 1 : idx);
    return D[(size_t) i].beats * 60.0 / (bpm > 1 ? bpm : 120.0);
}
// TAP: el usuario marca el pulso y caemos al BPM más cercano, no a los milisegundos más cercanos.
// Se redondea a 0,5 BPM y se encaja en el rango musical doblando o partiendo hasta 40..240.
inline double tapToBpm (double intervalSeconds)
{
    if (intervalSeconds <= 0.0001) return 120.0;
    double b = 60.0 / intervalSeconds;
    while (b < 40.0)  b *= 2.0;
    while (b > 240.0) b *= 0.5;
    return std::round (b * 2.0) * 0.5;
}

// ---------------------------------------------------------------- ANALOG 0..4
// Cada modo cierra más la banda y satura más, como las cabezas de cinta de una BBD.
// `comp` devuelve el nivel: subir ANALOG no debe cambiar el volumen.
struct AnalogMode { double lpf, hpf, drive, comp, wowHz, wowMs, noise; };
inline const std::array<AnalogMode, 5>& analogModes()
{
    static const std::array<AnalogMode, 5> A {{
        { 20000, 20,  1.00, 1.000, 0.00, 0.000, 0.0      },   // 0 — OFF, digital limpio
        { 12000, 45,  1.08, 0.978, 0.42, 0.055, 0.000012 },   // 1 — cinta suave
        {  8200, 70,  1.20, 0.944, 0.57, 0.110, 0.000030 },   // 2 — BBD
        {  5600, 95,  1.38, 0.900, 0.73, 0.185, 0.000062 },   // 3 — cinta gastada
        {  3600, 130, 1.62, 0.848, 0.91, 0.280, 0.000115 } }}; // 4 — radio vieja
    return A;
}

enum class Mode { Mono = 0, PingPong = 1, Dual = 2 };
enum class PanWave { Sine = 0, Tri = 1, Square = 2 };

// ---------------------------------------------------------------- una unidad
struct UnitParams
{
    bool  on       = true;
    Mode  mode     = Mode::PingPong;
    bool  invL     = false, invR = false;
    float timeL    = 0.25f, timeR = 0.25f;   // segundos (ya resueltos de división o ms)
    float feedback = 34.f;                   // 0..200 %
    int   analog   = 0;                      // 0..4
    bool  lofi     = false;
    float hpf      = 20.f, lpf = 20000.f;
    float modDepth = 0.f,  modRate = 0.8f;   // % y Hz
    float panDepth = 0.f,  panRate = 0.5f;   // % y Hz
    PanWave panWave = PanWave::Sine;
    float duck     = 0.f;                    // 0..100 %
    float send     = 0.f;                    // envío al reverb, 0..100 %
    float mix      = 30.f;                   // 0..100 %
};

class Unit
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        N  = (int) std::ceil (fs * (kMaxTime + 0.02)) + 8;
        for (auto& b : buf) b.assign ((size_t) N, 0.f);
        xfStep = 1.f / (float) std::max (1.0, std::round (fs * 0.04));   // fundido de 40 ms al cambiar el tiempo
        atk = onePoleCoef (0.012, fs); rel = onePoleCoef (0.180, fs);
        envA = onePoleCoef (0.006, fs); envR = onePoleCoef (0.060, fs);
        mixK = onePoleCoef (0.020, fs);
        rng = 2463534242u;
        reset();
        applyFilters (true);
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        for (auto& c : hp) c.reset(); for (auto& c : lp) c.reset(); for (auto& c : tapeHp) c.reset();
        w = 0; env = 0; duckG = 1; modPh = 0; panPh = 0; wowPh = 0;
        for (auto& h : lofiHold) h = 0; for (auto& c : lofiCnt) c = 0;
        for (int s = 0; s < 2; ++s) { D[s] = std::max (1, (int) std::lround (0.25 * fs)); ND[s] = D[s]; xf[s] = 1.f; }
        mixS = -1.f;
    }
    void set (const UnitParams& p)
    {
        const bool reFilter = (p.hpf != P.hpf) || (p.lpf != P.lpf) || (p.analog != P.analog) || (p.lofi != P.lofi);
        P = p;
        if (reFilter) applyFilters (false);
        modInc = (float) (2 * kPi * clampf (P.modRate, 0.01f, 12.f) / fs);
        panInc = (float) (2 * kPi * clampf (P.panRate, 0.01f, 12.f) / fs);
        const auto& A = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        wowInc = (float) (2 * kPi * A.wowHz / fs);
        // tiempos: si cambian, fundido cruzado de 40 ms en vez de un salto
        const float tt[2] = { clampf (P.timeL, 0.002f, (float) kMaxTime), clampf (P.timeR, 0.002f, (float) kMaxTime) };
        for (int s = 0; s < 2; ++s)
        {
            const int d = std::max (1, std::min (N - 8, (int) std::lround (tt[s] * fs)));
            if (xf[s] >= 1.f && d != D[s]) { ND[s] = d; xf[s] = 0.f; }
        }
        if (mixS < 0) mixS = P.mix * 0.01f;
    }
    const UnitParams& params() const { return P; }

    // in: estéreo seco · outL/outR: se SUMA el húmedo ya mezclado · sendOut: se SUMA el envío mono al reverb
    void process (const float* inL, const float* inR, float* outL, float* outR, float* sendOut, int n)
    {
        if (! P.on) { // soltar la cola suavemente y salir
            if (mixS > 0.0001f) { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); mixS = 0.f; }
            return;
        }
        const auto& A = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        const float fb     = clampf (P.feedback, 0.f, 200.f) * 0.01f;
        const float drive  = (float) A.drive, comp = (float) A.comp;
        const float wowAmt = (float) (A.wowMs * 0.001 * fs);
        const float noise  = (float) A.noise;
        const float duckD  = clampf (P.duck, 0.f, 100.f) * 0.20f;     // hasta −20 dB
        const float sendG  = clampf (P.send, 0.f, 100.f) * 0.01f;
        const float panD   = clampf (P.panDepth, 0.f, 100.f) * 0.01f;
        const float mixT   = clampf (P.mix, 0.f, 100.f) * 0.01f;
        const float sgnL   = P.invL ? -1.f : 1.f, sgnR = P.invR ? -1.f : 1.f;

        for (int i = 0; i < n; ++i)
        {
            const float xl = inL[i], xr = inR[i], m = 0.5f * (xl + xr);

            // --- detector para el ducking (sobre la señal seca) -------------
            const float a = std::max (std::fabs (xl), std::fabs (xr));
            env += (a - env) * (a > env ? envA : envR);
            const float lv = 20.f * std::log10 (env + 1e-9f);
            const float act = lv <= -50.f ? 0.f : (lv >= -24.f ? 1.f : (lv + 50.f) / 26.f);
            const float dTar = duckD > 0.f ? std::pow (10.f, -duckD * act / 20.f) : 1.f;
            duckG += (dTar - duckG) * (dTar < duckG ? atk : rel);

            // --- desplazamiento del cabezal: modulación + wow del modo analog
            float off = 0.f;
            if (P.modDepth > 0.f) { modPh += modInc; if (modPh > 6.2831853f) modPh -= 6.2831853f;
                off += (1.f + std::sin (modPh)) * 0.5f * (P.modDepth * 0.01f) * (float) (kModMaxMs * 0.001 * fs); }
            if (wowAmt > 0.f) { wowPh += wowInc; if (wowPh > 6.2831853f) wowPh -= 6.2831853f;
                off += (1.f + std::sin (wowPh * 1.0f) * 0.6f + std::sin (wowPh * 2.7f) * 0.4f) * 0.5f * wowAmt; }

            const float dl = read (0, off), dr = read (1, off);

            // --- escritura en las líneas según el modo ----------------------
            float wl, wr;
            switch (P.mode)
            {
                case Mode::PingPong:  wl = m  + fb * dr; wr = fb * dl;      break;   // la repetición rebota
                case Mode::Dual:      wl = xl + fb * dl; wr = xr + fb * dr; break;   // dos delays independientes
                case Mode::Mono:
                default:              wl = m  + fb * dl; wr = m  + fb * dr; break;
            }
            if (noise > 0.f) { wl += nz() * noise; wr += nz() * noise; }
            buf[0][(size_t) w] = loopFx (0, wl, drive, comp, A);
            buf[1][(size_t) w] = loopFx (1, wr, drive, comp, A);
            w = (w + 1 == N) ? 0 : w + 1;
            for (int s = 0; s < 2; ++s) if (xf[s] < 1.f) { xf[s] += xfStep; if (xf[s] >= 1.f) { xf[s] = 1.f; D[s] = ND[s]; } }

            // --- salida ------------------------------------------------------
            float yl = sgnL * dl, yr = sgnR * dr;
            if (panD > 0.f)   // AUTO PAN: paneo de los ecos, no del directo
            {
                panPh += panInc; if (panPh > 6.2831853f) panPh -= 6.2831853f;
                float s0;
                switch (P.panWave) {
                    case PanWave::Tri:    s0 = (float) (2.0 / kPi) * std::asin (std::sin (panPh)); break;
                    case PanWave::Square: s0 = std::sin (panPh) >= 0 ? 1.f : -1.f;                 break;
                    case PanWave::Sine:
                    default:              s0 = std::sin (panPh);                                   break;
                }
                // ley de paneo de potencia constante: el nivel total no se mueve
                const float th = (float) (kPi * 0.25 * (1.0 + panD * s0));
                yl *= (float) (std::cos (th) * 1.41421356f);
                yr *= (float) (std::sin (th) * 1.41421356f);
            }
            mixS += (mixT - mixS) * mixK;
            const float g = mixS * duckG;
            outL[i] += yl * g; outR[i] += yr * g;
            if (sendOut && sendG > 0.f) sendOut[i] += 0.5f * (yl + yr) * g * sendG;
        }
    }

private:
    inline float nz() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) ((int32_t) rng) * 4.6566128e-10f; }

    // lectura con interpolación lineal + fundido cruzado cuando cambia el tiempo
    inline float tap (int s, int d, float off) const
    {
        const auto& b = buf[(size_t) s];
        if (off <= 0.f) return b[(size_t) ((w - d + N) % N)];
        const float p = (float) d + off; const int i0 = (int) p; const float fr = p - (float) i0;
        const float a0 = b[(size_t) ((w - i0 + 2 * N) % N)], a1 = b[(size_t) ((w - i0 - 1 + 2 * N) % N)];
        return a0 + (a1 - a0) * fr;
    }
    inline float read (int s, float off) const
    {
        const float x = tap (s, D[s], off);
        return xf[s] >= 1.f ? x : x + (tap (s, ND[s], off) - x) * xf[s];
    }
    // efectos dentro del lazo: cada repetición los acumula
    inline float loopFx (int ch, float x, float drive, float comp, const AnalogMode& A)
    {
        if (useHp) x = hp[(size_t) ch].process (x);
        if (useLp) x = lp[(size_t) ch].process (x);
        if (A.hpf > 25.0) x = tapeHp[(size_t) ch].process (x);
        if (drive > 1.0001f) { x = std::tanh (x * drive) / drive / comp; }
        if (P.lofi)
        {
            const float q = 1024.f;                                   // 10 bits
            if (lofiCnt[(size_t) ch]-- <= 0) { lofiHold[(size_t) ch] = std::round (x * q) / q; lofiCnt[(size_t) ch] = 2; }
            x = lofiHold[(size_t) ch];
        }
        // red de seguridad: con feedback por encima del 100 % la cola crece, pero nunca revienta
        const float ab = std::fabs (x);
        if (ab > 0.9f) x = (x < 0 ? -1.f : 1.f) * (0.9f + 0.1f * std::tanh ((ab - 0.9f) / 0.1f));
        return x;
    }
    void applyFilters (bool force)
    {
        const auto& A = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        useHp = P.hpf > 20.5f;
        double lo = std::min ((double) P.lpf, fs * 0.45);
        lo = std::min (lo, A.lpf);
        if (P.lofi) lo = std::min (lo, 7000.0);
        useLp = lo < fs * 0.449 && lo < 19900.0;
        if (useHp || force) { const auto c = makeBiquad (BqType::HighPass, std::max (20.f, P.hpf), fs, 0.7071, 0); hp[0].c = hp[1].c = c; }
        if (useLp || force) { const auto c = makeBiquad (BqType::LowPass, std::max (200.0, lo), fs, 0.7071, 0); lp[0].c = lp[1].c = c; }
        if (A.hpf > 25.0 || force) { const auto c = makeBiquad (BqType::HighPass, A.hpf, fs, 0.7071, 0); tapeHp[0].c = tapeHp[1].c = c; }
    }

    UnitParams P;
    double fs = 48000; int N = 0, w = 0;
    std::array<std::vector<float>, 2> buf;
    int D[2] { 1, 1 }, ND[2] { 1, 1 }; float xf[2] { 1.f, 1.f }, xfStep = 0.001f;
    Biquad hp[2], lp[2], tapeHp[2]; bool useHp = false, useLp = false;
    float env = 0, duckG = 1, atk = 0.01f, rel = 0.01f, envA = 0.01f, envR = 0.01f;
    float modPh = 0, modInc = 0, panPh = 0, panInc = 0, wowPh = 0, wowInc = 0;
    float mixS = -1.f, mixK = 0.02f;
    std::array<float, 2> lofiHold {}; std::array<int, 2> lofiCnt {};
    uint32_t rng = 2463534242u;
};

} // namespace ac
