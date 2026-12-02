// PITCH FIX — afinación automática: detección YIN + corrección por re-muestreo síncrono al periodo (sin "chipmunk" en correcciones pequeñas).
// Latencia fija de 1024 muestras (se informa al DAW).
// DRIFT: «bend de guitarra» entre notas. Cuando la nota objetivo cambia, la afinación corregida se desliza de la
//   nota anterior a la nueva con una curva en S (0 % = salto inmediato, robótico · 50 % ≈ 100 ms · 100 % ≈ 250 ms).
//   Funciona igual subiendo y bajando, siempre llega a la nota correcta, y no es dry/wet ni cambia el RETUNE SPEED.
#pragma once
#include "Common.h"

namespace dn {

class PitchFix
{
public:
    static constexpr int D = 1024, BUF = 8192, W = 1024, HOP = 128;
    static int latency() { return D; }
    enum Scale { Chromatic = 0, Major, Minor };

    void prepare (double sampleRate)
    {
        fs = sampleRate; for (auto& b : buf) b.assign (BUF, 0); yb.assign (W * 2, 0); dsum.assign (W / 2, 0);
        ampS.setTime (0.03, fs); reset();
        minLag = (int) (fs / 1000); maxLag = std::min (W / 2 - 2, (int) (fs / 70));
    }
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); std::fill (yb.begin(), yb.end(), 0.f); w = 0; d = D; d2 = D; xf = 1; hop = 0; ratio = 1; corr = 0; period = 256; voiced = false; yp = 0; }
    // key: 0 = C … 11 = B · scale: 0 cromática, 1 mayor, 2 menor · speed/humanize/amount: 0–100 %
    void set (bool on_, int key_, int scale_, float speedPct, float humanPct, float amountPct, float driftPct = 0)
    { on = on_; key = key_; scale = scale_; speed = clampf (speedPct / 100.f, 0, 1); human = clampf (humanPct / 100.f, 0, 1); amt = clampf (amountPct / 100.f, 0, 1); drift = clampf (driftPct / 100.f, 0, 1); }
    static float bendSeconds (float drift01) { return 0.25f * std::pow (drift01, 1.25f); }   // duración del bend entre notas
    static float sCurve (float u) { u = u < 0 ? 0 : u > 1 ? 1 : u; return u * u * u * (u * (u * 6 - 15) + 10); }   // curva en S suave (smootherstep)
    // información para la interfaz
    std::atomic<float> noteIn { -1 }, noteOut { -1 }, centsOff { 0 };
    std::atomic<float> outCents { 0 };   // desviación de la voz ya corregida (para el afinador)

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            buf[0][(size_t) w] = xl; buf[1][(size_t) w] = xr;
            yb[(size_t) yp] = 0.5f * (xl + xr); yb[(size_t) (yp + W)] = yb[(size_t) yp]; yp = (yp + 1) % W;
            if (++hop >= HOP) { hop = 0; analyse(); }
            // re-muestreo: el retardo d se mueve 1−ratio por muestra; se mantiene dentro de ±1 periodo saltando periodos completos con fundido
            const float r = on ? ratio : 1.f;
            d += 1 - r; d2 += 1 - r;
            if (xf >= 1)
            {
                const float P = (float) period;
                if (d > D + P) { d2 = d - P; xf = 0; } else if (d < D - P) { d2 = d + P; xf = 0; }
                else if (std::fabs (d - D) > 0.5f && std::fabs (r - 1) < 1e-6f && ! voiced) { d2 = (float) D; xf = 0; }   // sin corrección: volver suavemente al retardo exacto
            }
            float ol = read (0, d), orr = read (1, d);
            if (xf < 1)
            {
                const float xl2 = read (0, d2), xr2 = read (1, d2), g = 0.5f - 0.5f * std::cos ((float) kPi * xf);
                ol += (xl2 - ol) * g; orr += (xr2 - orr) * g;
                xf += 1.f / (float) std::min (512, std::max (64, period)); if (xf >= 1) { xf = 1; d = d2; }
            }
            L[i] = ol; if (R) R[i] = orr;
            w = (w + 1) % BUF;
        }
    }

private:
    float read (int c, float dd) const
    {
        const float rp = (float) w - dd; float fl = std::floor (rp); const float fr = rp - fl; int i0 = (int) fl;
        auto at = [&] (int k) { k %= BUF; if (k < 0) k += BUF; return buf[(size_t) c][(size_t) k]; };
        if (fr < 1e-6f) return at (i0);
        const float y0 = at (i0 - 1), y1 = at (i0), y2 = at (i0 + 1), y3 = at (i0 + 2);   // interpolación cúbica (Catmull-Rom)
        return y1 + 0.5f * fr * (y2 - y0 + fr * (2 * y0 - 5 * y1 + 4 * y2 - y3 + fr * (3 * (y1 - y2) + y3 - y0)));
    }
    bool allowed (int midi) const
    {
        if (scale == Chromatic) return true;
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
        const int pc = ((midi - key) % 12 + 12) % 12; const int* s = scale == Major ? maj : mnr; for (int k = 0; k < 7; ++k) if (s[k] == pc) return true; return false;
    }
    void analyse()
    {
        // YIN (diferencia normalizada acumulada) sobre la última ventana
        const float* x = &yb[(size_t) yp]; double e = 0; for (int i = 0; i < W; ++i) e += (double) x[i] * x[i];
        float f0 = 0;
        if (e / W > 1e-6)
        {
            double run = 0; int best = -1;
            for (int tau = 1; tau <= maxLag; ++tau)
            {
                double s = 0; for (int i = 0; i < W / 2; ++i) { const float df = x[i] - x[i + tau]; s += (double) df * df; }
                run += s; dsum[(size_t) tau] = (float) (s * tau / (run + 1e-12));
            }
            for (int tau = minLag; tau <= maxLag; ++tau) if (dsum[(size_t) tau] < 0.15f) { while (tau + 1 <= maxLag && dsum[(size_t) tau + 1] < dsum[(size_t) tau]) ++tau; best = tau; break; }
            if (best > 0)
            {
                const float a = dsum[(size_t) best - 1], b = dsum[(size_t) best], c = best + 1 <= maxLag ? dsum[(size_t) best + 1] : b;
                const float sh = (a - c) / (2 * (a - 2 * b + c) + 1e-12f); f0 = (float) fs / ((float) best + juce_clamp (sh));
            }
        }
        const float hopSec = (float) HOP / (float) fs;
        if (f0 > 0)
        {
            voiced = true; period = (int) std::lround (fs / f0);
            const float note = 69 + 12 * std::log2 (f0 / 440.f); int tgt = (int) std::lround (note);
            if (! allowed (tgt)) { int best = tgt; float bd = 99; for (int k = -6; k <= 6; ++k) if (allowed (tgt + k) && std::fabs (note - (float) (tgt + k)) < bd) { bd = std::fabs (note - (float) (tgt + k)); best = tgt + k; } tgt = best; }   // la nota permitida más cercana
            // DRIFT: la nota objetivo no salta, se «estira» como un bend de guitarra con curva en S
            if (! wasVoiced) { gFrom = gTo = gPos = (float) tgt; gT = 1; }                     // inicio de frase (tras >80 ms sin voz): sin bend
            else if ((float) tgt != gTo) { gFrom = gPos; gTo = (float) tgt; gT = 0; }            // cambio de nota: empieza el bend desde donde esté
            const float dur = bendSeconds (drift);
            if (gT < 1) { gT = dur > 1e-4f ? std::min (1.f, gT + hopSec / dur) : 1.f; gPos = gFrom + (gTo - gFrom) * sCurve (gT); }
            else gPos = gTo;
            const float dev = note - (float) tgt;
            const float want = (gPos - note) * amt;
            // HUMANIZE: en notas largas la corrección se relaja un poco
            if (tgt != lastTgt) { lastTgt = tgt; held = 0; } else held += hopSec;
            const float tau = 0.002f + 0.35f * (1 - speed) * (1 - speed) + human * 0.25f * std::min (1.f, held / 0.6f);
            corr += (want - corr) * (1 - std::exp (-hopSec / tau));
            ratio = std::pow (2.f, juce_clamp2 (corr) / 12);
            noteIn = note; noteOut = (float) tgt; centsOff = (note - (float) tgt) * 100;
            outCents = on ? (dev + juce_clamp2 (corr)) * 100 : dev * 100; wasVoiced = true; silentT = 0;
        }
        else { voiced = false; silentT += hopSec; if (silentT > 0.08f) wasVoiced = false;   // un tropiezo breve de la detección no corta el bend
               corr *= std::exp (-hopSec / 0.05f); ratio = std::pow (2.f, corr / 12); if (std::fabs (corr) < 1e-4f) { corr = 0; ratio = 1; } noteIn = -1; }
    }
    static float juce_clamp (float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }
    static float juce_clamp2 (float v) { return v < -12 ? -12 : v > 12 ? 12 : v; }

    double fs = 48000; std::array<std::vector<float>, 2> buf; std::vector<float> yb, dsum;
    int w = 0, hop = 0, yp = 0, period = 256, minLag = 48, maxLag = 500, lastTgt = -1; float d = D, d2 = D, xf = 1, ratio = 1, corr = 0, held = 0;
    bool on = true, voiced = false; int key = 0, scale = Chromatic; float speed = 0.5f, human = 0.2f, amt = 1, drift = 0, gFrom = 0, gTo = 0, gPos = 0, gT = 1, silentT = 1; bool wasVoiced = false; Smooth ampS;
};

} // namespace dn
