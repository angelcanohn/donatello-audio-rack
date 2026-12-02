// PITCH FIX — afinación automática: detección YIN + corrección por re-muestreo síncrono al periodo (sin "chipmunk" en correcciones pequeñas).
// Latencia fija de 1024 muestras (se informa al DAW).
// DRIFT: «bend de guitarra» entre notas. Cuando la nota objetivo cambia, la afinación corregida se desliza de la
//   nota anterior a la nueva con una curva en S (0 % = salto inmediato, robótico · 50 % ≈ 100 ms · 100 % ≈ 250 ms).
//   Funciona igual subiendo y bajando, siempre llega a la nota correcta, y no es dry/wet ni cambia el RETUNE SPEED.
#pragma once
#include "Common.h"
#include <atomic>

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
    void reset() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); std::fill (yb.begin(), yb.end(), 0.f); w = 0; d = D; d2 = D; xf = 1; hop = 0; ratio = 1; ratioT = 1; prevTotal = 0; corr = 0; period = 256; voiced = false; yp = 0; rq.fill (1); rqW = 0; wasVoiced = false; gOff0 = 0; gT = 1; curT = -1; }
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
            ratio += (ratioT - ratio) * (1.f / HOP) * 2.f; if (std::fabs (ratioT - ratio) < 1e-7f) ratio = ratioT;   // sin escalones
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
            if (best < 0) { int mi = minLag; for (int tau = minLag; tau <= maxLag; ++tau) if (dsum[(size_t) tau] < dsum[(size_t) mi]) mi = tau; if (dsum[(size_t) mi] < 0.32f) best = mi; }   // voz con aire
            if (best > 0)
            {
                const float a = dsum[(size_t) best - 1], b = dsum[(size_t) best], c = best + 1 <= maxLag ? dsum[(size_t) best + 1] : b;
                const float sh = (a - c) / (2 * (a - 2 * b + c) + 1e-12f); f0 = (float) fs / ((float) best + juce_clamp (sh));
            }
        }
        const float hopSec = (float) HOP / (float) fs;
        float total = 0;
        if (f0 > 0)
        {
            voiced = true; period = (int) std::lround (fs / f0);
            float raw = 69 + 12 * std::log2 (f0 / 440.f);
            // protección contra errores de octava: un salto de octava (típico error de detección) solo se acepta si se confirma ~15 ms
            bool fresh = ! wasVoiced;
            const float jd = std::fabs (raw - lastNote); const bool octaveLike = std::fabs (jd - 12) < 1.5f || std::fabs (jd - 24) < 1.5f || std::fabs (jd - 19) < 1.f;   // octava, dos octavas u octava+quinta
            if (wasVoiced && octaveLike) { if (++octCnt < 6) raw = lastNote; else { octCnt = 0; fresh = true; } } else octCnt = 0;   // confirmado: se acepta del todo
            // mediana de 3 lecturas (quita picos sueltos de la detección)
            if (fresh) nh[0] = nh[1] = nh[2] = raw; else { nh[2] = nh[1]; nh[1] = nh[0]; nh[0] = raw; }
            const float note = std::max (std::min (nh[0], nh[1]), std::min (std::max (nh[0], nh[1]), nh[2])); lastNote = note;
            const int cand = nearestAllowed (note);
            // nota objetivo con histéresis: solo cambia si la nueva está claramente más cerca y se mantiene ~18 ms
            // (o de inmediato en saltos grandes). Así el vibrato cerca del límite entre notas no hace saltar la afinación.
            bool sw = false;
            if (! wasVoiced) { curT = cand; pendT = 0; corr = 0; gOff = 0; gT = 1; }
            else if (cand != curT)
            {
                const bool clearly = std::fabs (note - (float) cand) + 0.18f < std::fabs (note - (float) curT);
                if (clearly) { if (cand == pend) pendT += hopSec; else { pend = cand; pendT = hopSec; } if (pendT >= 0.018f || std::fabs (note - (float) curT) > 1.2f) { curT = cand; sw = true; pendT = 0; } }
                else pendT = 0;
            }
            else pendT = 0;
            // DRIFT = bend: al cambiar de nota, la afinación de salida parte de donde estaba y llega a la nueva con una curva en S.
            // La parte de corrección normal sigue usando el RETUNE SPEED; el bend se suma aparte (no se suaviza dos veces).
            const float dur = bendSeconds (drift);
            if (sw && dur > 1e-4f)
            {
                const float outNow = prevOut;                                         // afinación que salía hasta ahora
                corr = ((float) curT - note) * amt;                                   // la corrección pasa ya a la nota nueva…
                gOff0 = juce_clampBend (outNow - (note + corr)); gT = 0;              // …y el bend cubre la diferencia (máx. ±2,5 semitonos)
            }
            if (gT < 1) gT = std::min (1.f, gT + hopSec / std::max (dur, 1e-4f));
            gOff = gOff0;
            // HUMANIZE: en notas largas la corrección se relaja un poco
            if (curT != lastTgt) { lastTgt = curT; held = 0; } else held += hopSec;
            const float tau = 0.002f + 0.35f * (1 - speed) * (1 - speed) + human * 0.25f * std::min (1.f, held / 0.6f);
            corr += (((float) curT - note) * amt - corr) * (1 - std::exp (-hopSec / tau));
            total = corr + gOff * (1 - sCurve (gT));
            const float dev = note - (float) curT;
            noteIn = note; noteOut = (float) curT; centsOff = dev * 100;
            outCents = on ? (dev + juce_clamp2 (total)) * 100 : dev * 100; wasVoiced = true; silentT = 0; prevOut = note + total; prevTotal = total;
        }
        else
        {
            voiced = false; silentT += hopSec; if (silentT > 0.08f) wasVoiced = false;   // un tropiezo breve de la detección no corta el bend
            if (silentT > 0.08f) { corr *= std::exp (-hopSec / 0.05f); gOff0 *= std::exp (-hopSec / 0.05f); if (std::fabs (corr) < 1e-4f) corr = 0; }   // hueco breve: se mantiene la corrección
            total = silentT > 0.08f ? corr + gOff0 * (1 - sCurve (gT)) : prevTotal; noteIn = -1;
        }
        // la corrección se aplica alineada con el audio que sale
        rq[(size_t) rqW] = std::pow (2.f, juce_clamp2 (total) / 12); rqW = (rqW + 1) % (int) rq.size();
        ratioT = rq[(size_t) ((rqW - 1 - kAlign + (int) rq.size()) % (int) rq.size())];
    }
    int nearestAllowed (float note) const
    {
        int t = (int) std::lround (note); if (allowed (t)) return t;
        int best = t; float bd = 99; for (int k = -6; k <= 6; ++k) if (allowed (t + k) && std::fabs (note - (float) (t + k)) < bd) { bd = std::fabs (note - (float) (t + k)); best = t + k; }
        return best;
    }
    static float juce_clampBend (float v) { return v < -2.5f ? -2.5f : v > 2.5f ? 2.5f : v; }
    static float juce_clamp (float v) { return v < -1 ? -1 : v > 1 ? 1 : v; }
    static float juce_clamp2 (float v) { return v < -12 ? -12 : v > 12 ? 12 : v; }

    double fs = 48000; std::array<std::vector<float>, 2> buf; std::vector<float> yb, dsum;
    int w = 0, hop = 0, yp = 0, period = 256, minLag = 48, maxLag = 500, lastTgt = -1; float d = D, d2 = D, xf = 1, ratio = 1, corr = 0, held = 0;
    bool on = true, voiced = false; int key = 0, scale = Chromatic; float speed = 0.5f, human = 0.2f, amt = 1, drift = 0, prevOut = 0, prevTotal = 0, ratioT = 1, gOff = 0, gOff0 = 0, gT = 1, silentT = 1, lastNote = 0, pendT = 0, nh[3] {}; bool wasVoiced = false;
    int curT = -1, pend = -1, octCnt = 0, rqW = 0; static constexpr int kAlign = 0; /* medido: la detección ya llega casi justa con el audio que sale */ std::array<float, 16> rq { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }; Smooth ampS;
};

} // namespace dn
