// AC DELAY — el conjunto: tres unidades, un reverb compartido y la etapa maestra.
// DRY, WET y OUTPUT son globales: las unidades solo tienen su MIX. Así solo hay un sitio donde se mueve el volumen.
#pragma once
#include "ACEngine.h"
#include "SpaceVerb.h"
#include <array>
#include <vector>

namespace ac {

enum class Space { Room = 0, Plate = 1, Hall = 2 };

// Un solo reverb para los envíos de las tres unidades. Reutiliza el motor de SPACE del rack.
class SendReverb
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        for (int k = 0; k < 3; ++k) layer[k].prepare (sampleRate, k);
        tmpL.assign ((size_t) std::max (16, maxBlock), 0.f);
        tmpR.assign ((size_t) std::max (16, maxBlock), 0.f);
        apply (true);
    }
    void reset() { for (auto& l : layer) l.reset(); }
    void set (Space s, float sizePct)
    {
        const float sz = clampf (sizePct, 0.f, 100.f);
        if (s == space && std::fabs (sz - size) < 0.01f) return;
        space = s; size = sz; apply (false);
    }
    void process (const float* send, float* oL, float* oR, int n)
    {
        auto& l = layer[(size_t) space];
        if (! l.active()) return;
        if ((int) tmpL.size() < n) { tmpL.assign ((size_t) n, 0.f); tmpR.assign ((size_t) n, 0.f); }
        std::fill (tmpL.begin(), tmpL.begin() + n, 0.f);
        std::fill (tmpR.begin(), tmpR.begin() + n, 0.f);
        l.process (send, tmpL.data(), tmpR.data(), n);
        for (int i = 0; i < n; ++i) { oL[i] += tmpL[(size_t) i]; oR[i] += tmpR[(size_t) i]; }
    }
private:
    void apply (bool /*force*/)
    {
        // rt base de cada espacio, estirado por SIZE (0..100 % → 0,55x .. 1,7x)
        static const double baseRt[3] = { 0.9, 1.9, 2.8 };
        const double k = 0.55 + (size / 100.0) * 1.15;
        for (int s = 0; s < 3; ++s)
        {
            const double lv = (s == (int) space) ? 1.0 : 0.0;
            layer[s].set (baseRt[s] * k, 0.45 + (size / 100.0) * 0.55, 0.35, 0.3, 0.0, 0.0, 0.0, k, lv);
        }
    }
    dn::SpaceLayer layer[3];
    std::vector<float> tmpL, tmpR;
    double fs = 48000; Space space = Space::Plate; float size = 46.f;
};

struct MasterParams
{
    bool  bypass = false;
    float dry    = 62.f;    // 0..100 %
    float wet    = 40.f;    // 0..100 %
    float output = 0.f;     // dB, −18..+18
    Space space  = Space::Plate;
    float size   = 46.f;    // 0..100 %
};

class ACDelayEngine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate; blk = std::max (16, maxBlock);
        for (auto& u : unit) u.prepare (sampleRate);
        rev.prepare (sampleRate, blk);
        wetL.assign ((size_t) blk, 0.f); wetR.assign ((size_t) blk, 0.f); snd.assign ((size_t) blk, 0.f);
        gK = onePoleCoef (0.020, fs);
        dryS = M.dry * 0.01f; wetS = M.wet * 0.01f; outS = (float) dn::dbToGain (M.output);
        for (auto& p : peak) p = 0.f;
    }
    void reset() { for (auto& u : unit) u.reset(); rev.reset(); for (auto& p : peak) p = 0.f; }

    void setUnit (int i, const UnitParams& p) { unit[(size_t) i].set (p); }
    const UnitParams& unitParams (int i) const { return unit[(size_t) i].params(); }
    void setMaster (const MasterParams& m) { M = m; rev.set (M.space, M.size); }
    const MasterParams& master() const { return M; }

    // Procesa en sitio. L y R deben tener n muestras.
    void process (float* L, float* R, int n)
    {
        if ((int) wetL.size() < n) { wetL.assign ((size_t) n, 0.f); wetR.assign ((size_t) n, 0.f); snd.assign ((size_t) n, 0.f); }
        if (M.bypass) { meter (L, R, n); return; }

        std::fill (wetL.begin(), wetL.begin() + n, 0.f);
        std::fill (wetR.begin(), wetR.begin() + n, 0.f);
        std::fill (snd.begin(),  snd.begin()  + n, 0.f);

        for (auto& u : unit) u.process (L, R, wetL.data(), wetR.data(), snd.data(), n);
        rev.process (snd.data(), wetL.data(), wetR.data(), n);

        const float dT = clampf (M.dry, 0.f, 100.f) * 0.01f;
        const float wT = clampf (M.wet, 0.f, 100.f) * 0.01f;
        const float oT = (float) dn::dbToGain (clampf (M.output, -18.f, 18.f));
        for (int i = 0; i < n; ++i)
        {
            dryS += (dT - dryS) * gK; wetS += (wT - wetS) * gK; outS += (oT - outS) * gK;
            L[i] = (L[i] * dryS + wetL[(size_t) i] * wetS) * outS;
            R[i] = (R[i] * dryS + wetR[(size_t) i] * wetS) * outS;
        }
        meter (L, R, n);
    }

    // pico de salida por canal, 0..1, con caída (para el medidor de la interfaz)
    float outPeak (int ch) const { return peak[(size_t) ch]; }

private:
    void meter (const float* L, const float* R, int n)
    {
        float pL = 0, pR = 0;
        for (int i = 0; i < n; ++i) { pL = std::max (pL, std::fabs (L[i])); pR = std::max (pR, std::fabs (R[i])); }
        const float fall = (float) std::exp (-n / (0.25 * fs));
        peak[0] = std::max (pL, peak[0] * fall);
        peak[1] = std::max (pR, peak[1] * fall);
    }
    Unit unit[kUnits];
    SendReverb rev;
    MasterParams M;
    std::vector<float> wetL, wetR, snd;
    double fs = 48000; int blk = 512;
    float dryS = 0.62f, wetS = 0.40f, outS = 1.f, gK = 0.02f;
    float peak[2] { 0.f, 0.f };
};

} // namespace ac
