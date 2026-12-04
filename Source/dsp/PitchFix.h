// PITCH FIX — afinación que solo actúa cuando la voz está asentada en una nota.
//
//  Idea: entre notas (subidas, bajadas, ligados, arrastres) el afinador NO hace nada: la voz pasa tal cual.
//  Cuando la voz se asienta en una nota, corrige solo su afinación MEDIA hacia la nota correcta, así el vibrato,
//  la expresión y los pequeños movimientos se conservan (se desplaza la nota entera, no se aplana).
//
//   · Detección: YIN + mediana de 3 lecturas + protección contra errores de octava.
//   · Afinación media: promedio de los últimos ~150 ms (un ciclo de vibrato) → quita el vibrato sin retrasar mucho.
//   · Transición: si esa afinación media se mueve rápido (pendiente) o está lejos de cualquier nota, es un cambio
//     de nota → la corrección se suelta en ~25 ms. Cuando vuelve a estar estable, entra con la velocidad SPEED.
//   · Notas fuera de la escala (KEY/SCALE): una nota asentada fuera de la escala se lleva a la nota de la escala más cercana.
//   · TRANSITION (0–100 %): en 0 los cambios de nota quedan libres; al subirlo, la corrección también actúa en ellos
//     (lleva la voz hacia la nota más cercana mientras se mueve), hasta la afinación dura en 100 %.
//     Por encima del 80 % también aplana el vibrato de las notas sostenidas: en 100 % la nota queda recta (efecto robot).
//   · Corrección: re-muestreo síncrono al periodo (sin «chipmunk» en correcciones pequeñas), relación en rampa.
//  Latencia fija de 1024 muestras (se informa al DAW).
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
        minLag = (int) (fs / 1000); maxLag = std::min (W / 2 - 2, (int) (fs / 70)); reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f); std::fill (yb.begin(), yb.end(), 0.f);
        w = 0; d = D; d2 = D; xf = 1; hop = 0; yp = 0; ratio = ratioT = 1; period = 256; voiced = wasVoiced = false; silentT = 1;
        corr = 0; lock = 0; slow = 0; slope = 0; octCnt = 0;
    }
    // key 0 = C … 11 = B · scale 0 cromática, 1 mayor, 2 menor · amount 0–100 % · speed 0–100 % · sens 0–100 %
    void set (bool on_, int key_, int scale_, float amountPct, float speedPct, float sensPct, float transPct = 0)
    { on = on_; key = key_; scale = scale_; amt = clampf (amountPct / 100.f, 0, 1); speed = clampf (speedPct / 100.f, 0, 1); sens = clampf (sensPct / 100.f, 0, 1); trans = clampf (transPct / 100.f, 0, 1); }
    // modo HARD TUNE (afinación dura, estilo urbano): corrige SIEMPRE la afinación instantánea a la nota de la escala,
    // incluidos cambios de nota y vibrato → saltos en escalón y voz «robótica». RETUNE 0–100 ms (0 = escalón inmediato)
    void setHard (bool h, float retuneMs) { hard = h; retune = clampf (retuneMs, 0, 200) * 0.001f; }
    static float transitionSeconds (float speed01) { return 0.12f * std::pow (1 - speed01, 1.5f) + 0.004f; }   // rapidez en las transiciones

    // información para la interfaz
    std::atomic<float> noteIn { -1 }, noteOut { -1 }, outCents { 0 }, lockAmt { 0 };

    // tiempos (públicos para pruebas e interfaz)
    static float attackSeconds (float speed01) { return 0.30f * std::pow (1 - speed01, 1.6f) + 0.015f; }   // cuánto tarda en «agarrar» una nota asentada
    static float slopeLimit (float sens01) { return 7.f - 5.f * sens01; }                                  // semitonos/s a partir de los cuales es transición

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            buf[0][(size_t) w] = xl; buf[1][(size_t) w] = xr;
            yb[(size_t) yp] = 0.5f * (xl + xr); yb[(size_t) (yp + W)] = yb[(size_t) yp]; yp = (yp + 1) % W;
            if (++hop >= HOP) { hop = 0; analyse(); }
            ratio += (ratioT - ratio) * (2.f / HOP);                       // rampa: sin escalones de afinación
            const float r = on ? ratio : 1.f;
            d += 1 - r; d2 += 1 - r;
            if (xf >= 1)
            {
                const float P = (float) period;
                if (d > D + P) { d2 = d - P; xf = 0; } else if (d < D - P) { d2 = d + P; xf = 0; }
                else if (std::fabs (d - D) > 0.5f && std::fabs (r - 1) < 1e-6f && ! voiced) { d2 = (float) D; xf = 0; }   // sin corrección: volver al retardo exacto
            }
            float ol = read (0, d), orr = read (1, d);
            if (xf < 1)
            {
                const float a = read (0, d2), b = read (1, d2), g = 0.5f - 0.5f * std::cos ((float) kPi * xf);
                ol += (a - ol) * g; orr += (b - orr) * g;
                xf += 1.f / (float) std::min (512, std::max (64, period)); if (xf >= 1) { xf = 1; d = d2; }
            }
            L[i] = ol; if (R) R[i] = orr;
            w = (w + 1) % BUF;
        }
    }

private:
    float read (int c, float dd) const
    {
        const float rp = (float) w - dd; const float fl = std::floor (rp), fr = rp - fl; const int i0 = (int) fl;
        const float* bb = buf[(size_t) c].data(); auto at = [bb] (int k) { return bb[k & (BUF - 1)]; };   // BUF es potencia de 2: & = módulo (también negativos)
        if (fr < 1e-6f) return at (i0);
        const float y0 = at (i0 - 1), y1 = at (i0), y2 = at (i0 + 1), y3 = at (i0 + 2);
        return y1 + 0.5f * fr * (y2 - y0 + fr * (2 * y0 - 5 * y1 + 4 * y2 - y3 + fr * (3 * (y1 - y2) + y3 - y0)));
    }
    bool allowed (int midi) const
    {
        if (scale == Chromatic) return true;
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
        const int pc = ((midi - key) % 12 + 12) % 12; const int* s = scale == Major ? maj : mnr; for (int k = 0; k < 7; ++k) if (s[k] == pc) return true; return false;
    }
    int nearestAllowed (float note) const
    {
        const int t = (int) std::lround (note); if (allowed (t)) return t;
        int best = t; float bd = 99; for (int k = -6; k <= 6; ++k) if (allowed (t + k) && std::fabs (note - (float) (t + k)) < bd) { bd = std::fabs (note - (float) (t + k)); best = t + k; }
        return best;
    }
    float detect()
    {
        const float* x = &yb[(size_t) yp]; double e = 0; for (int i = 0; i < W; ++i) e += (double) x[i] * x[i];
        if (e / W < 1e-6) return 0;
        double run = 0; int best = -1;
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            // 4 acumuladores dobles independientes (el compilador los vectoriza); mismo resultado salvo redondeo de 1e-16
            const float* xt = x + tau; double s0 = 0, s1 = 0, s2 = 0, s3 = 0;
            for (int i = 0; i < W / 2; i += 4)
            {
                const float d0 = x[i] - xt[i], d1 = x[i + 1] - xt[i + 1], d2 = x[i + 2] - xt[i + 2], d3 = x[i + 3] - xt[i + 3];
                s0 += (double) d0 * d0; s1 += (double) d1 * d1; s2 += (double) d2 * d2; s3 += (double) d3 * d3;
            }
            const double s = (s0 + s1) + (s2 + s3);
            run += s; dsum[(size_t) tau] = (float) (s * tau / (run + 1e-12));
        }
        for (int tau = minLag; tau <= maxLag; ++tau) if (dsum[(size_t) tau] < 0.15f) { while (tau + 1 <= maxLag && dsum[(size_t) tau + 1] < dsum[(size_t) tau]) ++tau; best = tau; break; }
        if (best < 0) { int mi = minLag; for (int tau = minLag; tau <= maxLag; ++tau) if (dsum[(size_t) tau] < dsum[(size_t) mi]) mi = tau; if (dsum[(size_t) mi] < 0.32f) best = mi; }   // voz con aire
        if (best <= 0) return 0;
        const float a = dsum[(size_t) best - 1], b = dsum[(size_t) best], c = best + 1 <= maxLag ? dsum[(size_t) best + 1] : b;
        const float sh = clampf ((a - c) / (2 * (a - 2 * b + c) + 1e-12f), -1, 1);
        return (float) fs / ((float) best + sh);
    }
    void analyse()
    {
        const float hopSec = (float) HOP / (float) fs, f0 = detect();
        if (f0 > 0)
        {
            voiced = true; period = (int) std::lround (fs / f0);
            float raw = 69 + 12 * std::log2 (f0 / 440.f);
            bool fresh = ! wasVoiced;
            const float jd = std::fabs (raw - last);
            if (wasVoiced && (std::fabs (jd - 12) < 1.5f || std::fabs (jd - 24) < 1.5f || std::fabs (jd - 19) < 1.f)) { if (++octCnt < 6) raw = last; else { octCnt = 0; fresh = true; } } else octCnt = 0;
            if (fresh) nh[0] = nh[1] = nh[2] = raw; else { nh[2] = nh[1]; nh[1] = nh[0]; nh[0] = raw; }
            const float note = std::max (std::min (nh[0], nh[1]), std::min (std::max (nh[0], nh[1]), nh[2])); last = note;
            if (hard)
            {
                int tgt = nearestAllowed (note);
                // histéresis: no salta de nota hasta pasar claramente la mitad del camino (evita parpadeo entre dos notas)
                if (lastT >= 0 && tgt != lastT && allowed (lastT) && std::fabs (note - (float) lastT) < 0.62f) tgt = lastT;
                lastT = tgt;
                const float want = ((float) tgt - note) * amt;
                corr += (want - corr) * (1 - std::exp (-hopSec / (retune + 0.0006f)));
                // la detección mira el audio más reciente (centro de la ventana + mediana ≈ 640 muestras atrás) y la salida
                // sale con 1024 de retardo: la corrección se aplica 3 análisis más tarde para caer sobre el mismo ciclo
                hardHist[(size_t) hardW] = corr; hardW = (hardW + 1) % (int) hardHist.size();
                const float c = hardHist[(size_t) ((hardW - 1 - kHardLag + (int) hardHist.size() * 2) % (int) hardHist.size())];
                noteIn = note; noteOut = (float) tgt; outCents = (note - (float) tgt + (on ? corr : 0.f)) * 100; lockAmt = on ? 1.f : 0.f;
                wasVoiced = true; silentT = 0; held = c; lock = 1;
                ratioT = std::pow (2.f, clampf (c, -2.f, 2.f) / 12);
                return;
            }
            // afinación media (sin vibrato) y su pendiente
            const int N = std::max (8, std::min (kAvg, (int) std::lround (0.15f / hopSec)));
            if (fresh) { for (auto& v : avg) v = note; avgSum = note * (float) N; avgW = 0; slow = note; slope = 0; lock = 0; inst = 0; offR = 0; lastT = -1; }
            else
            {
                avgSum += note - avg[(size_t) ((avgW - N + kAvg * 2) % kAvg)]; avg[(size_t) avgW] = note; avgW = (avgW + 1) % kAvg;
                const float prev = slow; slow = avgSum / (float) N; slope += ((slow - prev) / hopSec - slope) * (1 - std::exp (-hopSec / 0.02f));
            }
            // nota objetivo: la más cercana de la escala, con un poco de histéresis para que una nota cantada justo
            // a medio camino entre dos no salte de una a otra
            // (las voces suelen quedarse bajas: una nota hasta ~60 cents baja se lleva a la nota de arriba)
            int tgt = nearestAllowed (slow + kFlatBias);
            if (lastT >= 0 && tgt != lastT && std::fabs (slow - (float) lastT) < 0.8f && std::fabs (slow + kFlatBias - (float) lastT) < std::fabs (slow + kFlatBias - (float) tgt) + 0.2f) tgt = lastT;
            lastT = tgt;
            const float off = (float) tgt - slow;   // lo que le falta a la nota media (hasta la nota de la escala)
            // ¿nota asentada o transición? Solo cuenta la estabilidad: cualquier nota quieta se afina, aunque esté muy baja o muy alta
            const bool settled = std::fabs (slope) < slopeLimit (sens);
            // TRANSITION: corrección instantánea hacia la nota de la escala más cercana mientras la voz se mueve
            const float offI = (float) nearestAllowed (note) - note; inst += (offI - inst) * (1 - std::exp (-hopSec / transitionSeconds (speed)));
            const float tA = attackSeconds (speed), tR = 0.025f;
            lock += ((settled ? 1.f : 0.f) - lock) * (1 - std::exp (-hopSec / (settled ? tA : tR)));
            // la nota objetivo se elige con la afinación media; al cambiar de nota la corrección ya está suelta
            // efecto robot (TRANSITION > 80 %): en la nota sostenida se corrige la afinación instantánea, no solo la media
            const float robot = clampf ((trans - 0.8f) / 0.2f, 0, 1);
            offR += (((float) tgt - note) - offR) * (1 - std::exp (-hopSec / transitionSeconds (speed)));
            const float want = (((1 - robot) * off + robot * offR) * lock + trans * (1 - lock) * inst) * amt;
            const float tauF = settled ? 0.04f * (1 - robot) + 0.003f * robot : 0.008f;
            corr += (want - corr) * (1 - std::exp (-hopSec / tauF));   // suavizado final (rápido al soltar en una transición y en modo robot)
            noteIn = note; noteOut = (float) tgt; outCents = (note - (float) tgt + (on ? corr : 0.f)) * 100; lockAmt = on ? lock : 0.f;
            wasVoiced = true; silentT = 0; held = corr;
        }
        else
        {
            voiced = false; silentT += hopSec;
            if (silentT > 0.08f) { wasVoiced = false; lock *= std::exp (-hopSec / 0.03f); corr = held * lock; noteIn = -1; lockAmt = 0; }   // silencio real: se suelta
            else corr = held;                                                                                                            // hueco breve: se mantiene
        }
        ratioT = std::pow (2.f, clampf (corr, -2.f, 2.f) / 12);
    }

    double fs = 48000; std::array<std::vector<float>, 2> buf; std::vector<float> yb, dsum;
    int w = 0, hop = 0, yp = 0, period = 256, minLag = 48, maxLag = 500, octCnt = 0;
    static constexpr int kAvg = 128; std::array<float, kAvg> avg {}; float avgSum = 0; int avgW = 0;
    float d = D, d2 = D, xf = 1, ratio = 1, ratioT = 1, corr = 0, held = 0, lock = 0, slow = 0, slope = 0, last = 0, silentT = 1, nh[3] {};
    bool on = true, voiced = false, wasVoiced = false; int key = 0, scale = Chromatic; float amt = 1, speed = 0.6f, sens = 0.5f, trans = 0, inst = 0, offR = 0; int lastT = -1; static constexpr float kFlatBias = 0.1f; bool hard = false; float retune = 0; std::array<float, 8> hardHist {}; int hardW = 0; static constexpr int kHardLag = 3;
};

} // namespace dn
