// AC DELAY / DIMENSION X — tres unidades de delay idénticas (SLAPBACK · STEREO · LONG),
// cada una modelada 1 a 1 al estilo H-Delay Stereo:
//   · Estéreo verdadero (STEREO), PING PONG y DUAL L/R (tiempos L/R independientes), más MONO por compatibilidad.
//   · Inversión de fase independiente por canal (Ø L / Ø R).
//   · Hasta 3500 ms con interpolación cúbica Hermite y deslizamiento suave tipo cinta (pitch-glide) al mover DELAY.
//   · Feedback 0..200 % con saturación musical segura en auto-oscilación.
//   · ANALOG 0..4 (OFF + 4 curvas analógicas con piso de ruido auténtico), LO-FI, filtros HP/LP en el lazo.
//   · MODULATION con LFO triangular suave, BLUR (difusión estéreo allpass de 4 etapas), AUTO PAN y ducking.
// Sin dependencias de JUCE: se prueba fuera del plugin.
#pragma once
#include "Common.h"
#include <array>
#include <vector>
#include <cmath>

namespace ac {

using dn::clampf; using dn::Biquad; using dn::BqType; using dn::makeBiquad;
using dn::onePoleCoef; using dn::kPi;

constexpr int    kUnits    = 3;
constexpr double kMaxTime  = 3.6;     // segundos: cubre los 3500 ms del H-Delay + margen para modulación
constexpr double kModMaxMs = 6.0;     // desplazamiento máximo del cabezal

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
// Cada modo cierra más la banda, satura un poco más y añade el carácter/piso analógico del H-Delay.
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

enum class Mode { Mono = 0, PingPong = 1, Dual = 2, Stereo = 3 };
enum class PanWave { Sine = 0, Tri = 1, Square = 2 };

// ---------------------------------------------------------------- difusor estéreo para BLUR (DISTANCE)
// 4 filtros allpass en cascada por canal con longitudes primas decorrelacionadas (suaviza transientes
// de consonantes y empuja el eco hacia atrás en el espacio sin añadir color metálico).
struct AllpassStage
{
    std::vector<float> b;
    int idx = 0, len = 1;
    void prepare (int samples) { len = std::max (1, samples); b.assign ((size_t) len, 0.f); idx = 0; }
    void reset() { std::fill (b.begin(), b.end(), 0.f); idx = 0; }
    inline float process (float x, float g)
    {
        const float d = b[(size_t) idx];
        const float v = x + g * d;
        b[(size_t) idx] = v;
        if (++idx >= len) idx = 0;
        return d - g * v;
    }
};

// ---------------------------------------------------------------- una unidad
struct UnitParams
{
    bool  on       = true;
    Mode  mode     = Mode::Stereo;
    bool  invL     = false, invR = false;
    float timeL    = 0.25f, timeR = 0.25f;   // segundos (ya resueltos de división o ms)
    float feedback = 34.f;                   // 0..200 %
    int   analog   = 0;                      // 0..4
    bool  lofi     = false;
    bool  fltOn    = true;                   // bypass del bloque FILTERS
    float hpf      = 20.f, lpf = 20000.f;
    bool  modOn    = true;                   // bypass del bloque MODULATION
    float modDepth = 0.f,  modRate = 0.8f;   // % y Hz
    bool  blurOn   = true;                   // bypass del bloque BLUR
    float blur     = 0.f;                    // 0..100 % (DISTANCE / difusión de ecos)
    bool  panOn    = true;                   // bypass del bloque AUTO PAN
    float panDepth = 0.f,  panRate = 0.5f;   // % y Hz
    bool  panSync  = false;                  // sincronizado a la grilla del DAW
    double panBeats = 1.0;                   // duración del ciclo en negras cuando panSync == true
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
        N  = (int) std::ceil (fs * (kMaxTime + 0.03)) + 16;
        for (auto& b : buf) b.assign ((size_t) N, 0.f);
        glideK = onePoleCoef (0.065, fs);         // deslizamiento suave tipo cinta al mover DELAY
        atk    = onePoleCoef (0.012, fs); rel  = onePoleCoef (0.180, fs);
        envA   = onePoleCoef (0.006, fs); envR = onePoleCoef (0.060, fs);
        mixK   = onePoleCoef (0.018, fs);
        blurK  = onePoleCoef (0.025, fs);
        // longitudes primas decorrelacionadas L / R para difusión sedosa sin resonancias metálicas
        static constexpr double kApMsL[4] = { 3.73, 6.17, 9.71, 14.33 };
        static constexpr double kApMsR[4] = { 4.19, 6.83, 10.39, 15.23 };
        for (int k = 0; k < 4; ++k)
        {
            ap[0][k].prepare ((int) std::lround (kApMsL[k] * 0.001 * fs));
            ap[1][k].prepare ((int) std::lround (kApMsR[k] * 0.001 * fs));
        }
        rng = 2463534242u;
        reset();
        applyFilters (true);
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        for (auto& c : hp) c.reset(); for (auto& c : lp) c.reset(); for (auto& c : tapeHp) c.reset();
        for (int ch = 0; ch < 2; ++ch) { for (int k = 0; k < 4; ++k) ap[ch][k].reset(); blurLp[ch] = 0.f; }
        w = 0; env = 0; duckG = 1; modPh = 0; panPh = 0; wowPh = 0;
        for (auto& h : lofiHold) h = 0; for (auto& c : lofiCnt) c = 0;
        for (int s = 0; s < 2; ++s) { curD[s] = tarD[s] = std::max (2.f, (float) (0.25 * fs)); }
        delayInit = false;
        mixS = -1.f; blurS = 0.f;
    }
    void set (const UnitParams& p)
    {
        const bool reFilter = (p.hpf != P.hpf) || (p.lpf != P.lpf) || (p.analog != P.analog)
                           || (p.lofi != P.lofi) || (p.fltOn != P.fltOn);
        P = p;
        if (reFilter) applyFilters (false);
        modInc = (float) (clampf (P.modRate, 0.01f, 12.f) / fs);             // ciclos/muestra para LFO triangular 0..1
        panInc = (float) (2.0 * kPi * clampf (P.panRate, 0.01f, 12.f) / fs);
        const auto& A = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        wowInc = (float) (2.0 * kPi * A.wowHz / fs);
        // tiempos: al inicializar engancha exacto; en marcha desliza el cabezal suavemente (pitch-glide tipo H-Delay)
        const float tt[2] = { clampf (P.timeL, 0.001f, (float) kMaxTime), clampf (P.timeR, 0.001f, (float) kMaxTime) };
        for (int s = 0; s < 2; ++s)
        {
            tarD[s] = clampf ((float) (tt[s] * fs), 2.f, (float) (N - 10));
            if (! delayInit) curD[s] = tarD[s];
        }
        delayInit = true;
        if (mixS < 0.f) mixS = P.on ? (P.mix * 0.01f) : 0.f;
    }
    const UnitParams& params() const { return P; }

    // in: estéreo seco (inR puede ser nullptr en pistas mono) · outL/outR: se SUMA el húmedo ya mezclado
    void process (const float* inL, const float* inR, float* outL, float* outR, float* sendOut, int n,
                  bool playing = false, double ppqStart = 0.0)
    {
        const float mixT = P.on ? (clampf (P.mix, 0.f, 100.f) * 0.01f) : 0.f;
        if (! P.on && mixS < 1e-5f)
        {
            if (hasAudio)
            {
                for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
                for (int ch = 0; ch < 2; ++ch) { for (int k = 0; k < 4; ++k) ap[ch][k].reset(); blurLp[ch] = 0.f; }
                hasAudio = false;
            }
            return;
        }
        hasAudio = true;

        const auto& A      = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        const float fb     = clampf (P.feedback, 0.f, 200.f) * 0.01f;
        const float drive  = (float) A.drive, comp = (float) A.comp;
        const float wowAmt = (float) (A.wowMs * 0.001 * fs);
        const float noise  = (float) A.noise;
        const float duckD  = clampf (P.duck, 0.f, 100.f) * 0.20f;     // hasta −20 dB
        const float sendG  = clampf (P.send, 0.f, 100.f) * 0.01f;
        const float modD   = P.modOn  ? (clampf (P.modDepth, 0.f, 100.f) * 0.01f) : 0.f;
        const float panD   = P.panOn  ? (clampf (P.panDepth, 0.f, 100.f) * 0.01f) : 0.f;
        const float blurT  = P.blurOn ? (clampf (P.blur,     0.f, 100.f) * 0.01f) : 0.f;
        const float sgnL   = P.invL ? -1.f : 1.f, sgnR = P.invR ? -1.f : 1.f;
        const float modMax = (float) (kModMaxMs * 0.001 * fs);
        const bool  needDuck = (duckD > 0.f) || (duckG < 0.9999f);
        const bool  needGlide = (std::fabs (tarD[0] - curD[0]) > 0.001f) || (std::fabs (tarD[1] - curD[1]) > 0.001f);
        if (panD > 0.f && P.panSync && playing && P.panBeats > 0.0)
        {
            const double cyc = std::fmod (ppqStart / P.panBeats, 1.0);
            panPh = (float) ((cyc < 0.0 ? cyc + 1.0 : cyc) * 2.0 * kPi);
        }

        for (int i = 0; i < n; ++i)
        {
            const float xl = inL[i], xr = inR ? inR[i] : xl, m = 0.5f * (xl + xr);

            // --- detector para el ducking (solo se calcula si está activo) ---
            if (needDuck)
            {
                const float a = std::max (std::fabs (xl), std::fabs (xr));
                env += (a - env) * (a > env ? envA : envR);
                const float lv  = 20.f * std::log10 (env + 1e-9f);
                const float act = lv <= -50.f ? 0.f : (lv >= -24.f ? 1.f : (lv + 50.f) / 26.f);
                const float dTar = duckD > 0.f ? std::pow (10.f, -duckD * act / 20.f) : 1.f;
                duckG += (dTar - duckG) * (dTar < duckG ? atk : rel);
            }

            // --- deslizamiento suave del cabezal (pitch-glide tipo H-Delay) ---
            if (needGlide)
            {
                curD[0] += (tarD[0] - curD[0]) * glideK;
                curD[1] += (tarD[1] - curD[1]) * glideK;
            }
            else
            {
                curD[0] = tarD[0];
                curD[1] = tarD[1];
            }

            // --- modulación con LFO triangular (como H-Delay) + wow analógico ---
            float off = 0.f;
            if (modD > 0.f)
            {
                modPh += modInc; if (modPh >= 1.f) modPh -= 1.f;
                // onda triangular en [0, 1]
                const float tri = modPh < 0.5f ? (modPh * 2.f) : (2.f - modPh * 2.f);
                off += tri * modD * modMax;
            }
            if (wowAmt > 0.f)
            {
                wowPh += wowInc; if (wowPh > 6.2831853f) wowPh -= 6.2831853f;
                off += (1.f + std::sin (wowPh) * 0.6f + std::sin (wowPh * 2.7f) * 0.4f) * 0.5f * wowAmt;
            }

            const float dl = readHermite (0, curD[0] + off);
            const float dr = readHermite (1, curD[1] + off);

            // --- escritura en las líneas según el modo -----------------------
            float wl, wr;
            switch (P.mode)
            {
                case Mode::PingPong:  wl = m  + fb * dr; wr = fb * dl;      break;   // rebote L ↔ R
                case Mode::Dual:
                case Mode::Stereo:    wl = xl + fb * dl; wr = xr + fb * dr; break;   // estéreo verdadero (L→L, R→R)
                case Mode::Mono:
                default:              wl = m  + fb * dl; wr = m  + fb * dr; break;   // compatibilidad AC Delay
            }
            if (noise > 0.f) { wl += nz() * noise; wr += nz() * noise; }
            buf[0][(size_t) w] = loopFx (0, wl, drive, comp, A);
            buf[1][(size_t) w] = loopFx (1, wr, drive, comp, A);
            if (++w >= N) w = 0;

            // --- BLUR (DISTANCE): difusión estéreo allpass de 4 etapas -------
            float yl = dl, yr = dr;
            blurS += (blurT - blurS) * blurK;
            if (blurS > 0.001f)
            {
                const float gAp = 0.60f * blurS;
                float bl = yl, br = yr;
                for (int k = 0; k < 4; ++k) { bl = ap[0][k].process (bl, gAp); br = ap[1][k].process (br, gAp); }
                // ligera absorción de aire en distancia alta para empujar el eco hacia atrás
                const float damp = 0.16f + 0.84f * (1.f - blurS * 0.62f);
                blurLp[0] += (bl - blurLp[0]) * damp;
                blurLp[1] += (br - blurLp[1]) * damp;
                yl += (blurLp[0] - yl) * blurS;
                yr += (blurLp[1] - yr) * blurS;
            }

            // --- AUTO PAN (potencia constante, antes de Ø L / Ø R para no cancelar fase)
            if (panD > 0.f)
            {
                panPh += panInc; if (panPh > 6.2831853f) panPh -= 6.2831853f;
                float s0;
                switch (P.panWave)
                {
                    case PanWave::Tri:    s0 = (float) (2.0 / kPi) * std::asin (std::sin (panPh)); break;
                    case PanWave::Square: s0 = std::sin (panPh) >= 0.f ? 1.f : -1.f;               break;
                    case PanWave::Sine:
                    default:              s0 = std::sin (panPh);                                   break;
                }
                const float th = (float) (kPi * 0.25 * (1.0 + panD * s0));
                yl *= (float) (std::cos (th) * 1.41421356f);
                yr *= (float) (std::sin (th) * 1.41421356f);
            }

            // --- inversión de fase por canal (Ø L / Ø R) y mezcla ------------
            yl *= sgnL; yr *= sgnR;
            mixS += (mixT - mixS) * mixK;
            const float g = mixS * duckG;
            outL[i] += yl * g;
            if (outR) outR[i] += yr * g;
            if (sendOut && sendG > 0.f) sendOut[i] += 0.5f * (yl + yr) * g * sendG;
        }
    }

private:
    inline float nz() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) ((int32_t) rng) * 4.6566128e-10f; }

    // interpolación cúbica de Hermite de 4 puntos: conserva los agudos al modular o deslizar el tiempo
    inline float readHermite (int s, float d) const
    {
        const auto& b = buf[(size_t) s];
        const int i0 = (int) d;
        const float t = d - (float) i0;
        if (t < 1e-6f)
        {
            int p = w - i0; if (p < 0) p += N;
            return b[(size_t) p];
        }
        auto at = [&] (int idx) -> float { int p = idx; while (p < 0) p += N; while (p >= N) p -= N; return b[(size_t) p]; };
        const int base = w - i0;
        const float ym1 = at (base + 1);
        const float y0  = at (base);
        const float y1  = at (base - 1);
        const float y2  = at (base - 2);
        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    // efectos dentro del lazo de feedback: cada repetición los acumula como en H-Delay
    inline float loopFx (int ch, float x, float drive, float comp, const AnalogMode& A)
    {
        if (useHp) x = hp[(size_t) ch].process (x);
        if (useLp) x = lp[(size_t) ch].process (x);
        if (A.hpf > 25.0) x = tapeHp[(size_t) ch].process (x);
        if (drive > 1.0001f) { x = std::tanh (x * drive) / drive / comp; }
        if (P.lofi)
        {
            const float q = 1024.f;                                   // 10–12 bits + bajada de sample rate estilo digital vintage
            if (lofiCnt[(size_t) ch]-- <= 0) { lofiHold[(size_t) ch] = std::round (x * q) / q; lofiCnt[(size_t) ch] = 2; }
            x = lofiHold[(size_t) ch];
        }
        // red de seguridad musical: con feedback > 100 % auto-oscila sin reventar nunca
        const float ab = std::fabs (x);
        if (ab > 0.9f) x = (x < 0.f ? -1.f : 1.f) * (0.9f + 0.1f * std::tanh ((ab - 0.9f) / 0.1f));
        return x;
    }

    void applyFilters (bool force)
    {
        const auto& A = analogModes()[(size_t) std::min (4, std::max (0, P.analog))];
        const bool prevHp = useHp, prevLp = useLp;
        const float effHp = P.fltOn ? P.hpf : 20.f;
        const float effLp = P.fltOn ? P.lpf : 20000.f;
        useHp = effHp > 20.5f;
        double lo = std::min ((double) effLp, fs * 0.45);
        lo = std::min (lo, A.lpf);
        if (P.lofi) lo = std::min (lo, 7000.0);
        useLp = lo < fs * 0.449 && lo < 19900.0;
        if (useHp && ! prevHp) { hp[0].reset(); hp[1].reset(); }
        if (useLp && ! prevLp) { lp[0].reset(); lp[1].reset(); }
        if (useHp || force) { const auto c = makeBiquad (BqType::HighPass, std::max (20.f, effHp), fs, 0.7071, 0); hp[0].c = hp[1].c = c; }
        if (useLp || force) { const auto c = makeBiquad (BqType::LowPass, std::max (40.0, lo), fs, 0.7071, 0); lp[0].c = lp[1].c = c; }
        if (A.hpf > 25.0 || force) { const auto c = makeBiquad (BqType::HighPass, A.hpf, fs, 0.7071, 0); tapeHp[0].c = tapeHp[1].c = c; }
    }

    UnitParams P;
    double fs = 48000; int N = 0, w = 0;
    std::array<std::vector<float>, 2> buf;
    float curD[2] { 12000.f, 12000.f }, tarD[2] { 12000.f, 12000.f }, glideK = 0.001f;
    bool delayInit = false, hasAudio = false;
    Biquad hp[2], lp[2], tapeHp[2]; bool useHp = false, useLp = false;
    AllpassStage ap[2][4]; float blurLp[2] { 0.f, 0.f }, blurS = 0.f, blurK = 0.02f;
    float env = 0, duckG = 1, atk = 0.01f, rel = 0.01f, envA = 0.01f, envR = 0.01f;
    float modPh = 0, modInc = 0, panPh = 0, panInc = 0, wowPh = 0, wowInc = 0;
    float mixS = -1.f, mixK = 0.02f;
    std::array<float, 2> lofiHold {}; std::array<int, 2> lofiCnt {};
    uint32_t rng = 2463534242u;
};

} // namespace ac
