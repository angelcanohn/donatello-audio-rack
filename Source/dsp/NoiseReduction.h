// NOISE GATE — puerta clásica por umbral en dB, pensada para voz.
//  · detector RMS rápido (2 ms) sobre la banda de la voz (100 Hz – 3,5 kHz)
//  · para ABRIR, el nivel tiene que pasar el umbral de forma sostenida 12 ms: un clic de teclado (2–6 ms) no la abre
//  · lookahead de 1024 muestras (21 ms a 48 kHz): aun con esa espera, la puerta ya está abierta cuando llega la palabra
//  · histéresis de 4 dB + HOLD de 80 ms: no "tartamudea" en las colas ni entre sílabas
//  · RELEASE lineal en dB hasta RANGE (la profundidad del cierre)
// Latencia fija de 1024 muestras (se informa al DAW, que la compensa). Apagado = señal retrasada exacta.
#pragma once
#include "Common.h"
#include <atomic>
#include <array>

namespace dn {

class NoiseReduction
{
public:
    static constexpr int LA = 1024;
    static int latency() { return LA; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hp.c = makeBiquad (BqType::HighPass, 100, fs, 0.707, 0); lp.c = makeBiquad (BqType::LowPass, std::min (3500.0, fs * 0.45), fs, 0.707, 0);
        chunkN = std::max (64, (int) std::lround (0.0117 * fs));   // historial de ~3 s para la pantalla
        rmsK = onePoleCoef (0.002, fs); minRun = (int) std::min (0.012 * fs, LA * 0.6); attK = onePoleCoef (0.0006, fs); holdN = (int) std::lround (0.08 * fs);
        reset();
    }
    void reset()
    {
        for (auto& d : dl) std::fill (d.begin(), d.end(), 0.f);
        pos = 0; ms = 0; run = 0; gDb = -range; open = false; holdLeft = 0; hp.reset(); lp.reset();
    }
    // thrDb −80…0 · rangeDb 0…80 (cuánto baja al cerrar) · releaseMs 20…1000
    void set (bool on_, float thrDb, float rangeDb, float releaseMs)
    {
        on = on_; thr = clampf (thrDb, -90, 0); range = clampf (rangeDb, 0, 90);
        relStep = range / (float) (clampf (releaseMs, 5, 3000) * 0.001 * fs);
    }
    float getReductionDb() const { return gDbOut; }     // atenuación actual (≤ 0)
    float getLevelDb() const { return lvlDb; }          // nivel del detector
    bool isOpen() const { return open; }

    void process (float* L, float* R, int n)
    {
        float lvlMax = -120;
        for (int i = 0; i < n; ++i)
        {
            const float xl = L[i], xr = R ? R[i] : xl;
            // detector en la banda de la voz
            const float sc = lp.process (hp.process (0.5f * (xl + xr)));
            ms += (sc * sc - ms) * rmsK;
            const float lv = 10.f * std::log10 (ms + 1e-14f) + 3.01f;     // RMS → equivalente de pico de un seno (como lee un medidor)
            lvlMax = std::max (lvlMax, lv);
            run = lv > thr ? run + 1 : 0;
            if (run >= minRun || (open && lv > thr)) { open = true; holdLeft = holdN; }
            else if (! open) {}
            else if (lv < thr - 4) { if (holdLeft > 0) --holdLeft; else open = false; }
            else if (holdLeft > 0) --holdLeft;

            if (open) gDb += (0.f - gDb) * attK;
            else gDb = std::max (-range, gDb - relStep);
            if (gDb < -range) gDb = -range;

            const float g = on ? (gDb > -89.f ? std::pow (10.f, gDb / 20.f) : 0.f) : 1.f;
            const float dLv = dl[0][(size_t) pos], dRv = dl[1][(size_t) pos];
            dl[0][(size_t) pos] = xl; dl[1][(size_t) pos] = xr; pos = (pos + 1) % LA;
            L[i] = dLv * g; if (R) R[i] = dRv * g;
            // historial para la pantalla: nivel de lo que entra (alineado con la salida) y cuánto se baja
            chPk = std::max (chPk, std::max (std::abs (dLv), std::abs (dRv))); chG = std::min (chG, on ? gDb : 0.f);
            if (++chCount >= chunkN)
            {
                const int w = hW.load (std::memory_order_relaxed) % HN;
                hLvl[(size_t) w].store (20.f * std::log10 (chPk + 1e-9f), std::memory_order_relaxed); hGain[(size_t) w].store (chG, std::memory_order_relaxed);
                hW.store (w + 1, std::memory_order_release); chCount = 0; chPk = 0; chG = 0;
            }
        }
        lvlDb = lvlMax; gDbOut = on ? gDb : 0.f;
    }

    // historial (lo lee la interfaz): HN columnas, la última escrita es hW−1
    static constexpr int HN = 256;
    std::array<std::atomic<float>, HN> hLvl {}, hGain {}; std::atomic<int> hW { 0 };

private:
    int chunkN = 562, chCount = 0; float chPk = 0, chG = 0;
    double fs = 48000; Biquad hp, lp; std::array<std::vector<float>, 2> dl { std::vector<float> (LA, 0.f), std::vector<float> (LA, 0.f) };
    int pos = 0, holdN = 3840, holdLeft = 0, run = 0, minRun = 576; bool on = true, open = false;
    float ms = 0, rmsK = 0.003f, attK = 0.03f, thr = -45, range = 40, relStep = 0.005f, gDb = -40, gDbOut = 0, lvlDb = -120;
};

} // namespace dn
