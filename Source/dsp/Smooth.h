// SMOOTH — supresor de resonancias dinámico (estilo «soothe»):
//  · cada ~5 ms mira el espectro (FFT de 1024, 4 solapes) y compara cada frecuencia con su vecindario (≈ 1 octava, en potencia)
//  · lo que sobresale del vecindario más que SELECTIVITY es una resonancia: se baja solo eso, solo mientras suena
//  · DEPTH = cuánto baja (y hasta dónde) · SHARPNESS = qué tan estrechas son las resonancias que busca (alto = picos finos)
//  · SELECTIVITY = cuánto tiene que sobresalir para tocarlo (alto = solo lo muy evidente) · SOFT / HARD = suave y lento / firme y rápido
//  · rango LOW–HIGH: dónde trabaja (bordes suaves) · DELTA: escuchar solo lo que se quita · MIX paralelo alineado
// Latencia fija de 1024 muestras (se informa al DAW). Apagado o DEPTH 0 = señal retrasada exacta.
#pragma once
#include "Common.h"
#include "FFT.h"
#include <array>
#include <algorithm>
#include <vector>

namespace dn {

class ResoSmooth
{
public:
    static constexpr int N = 1024, H = 256, B = N / 2 + 1, NV = 48;   // NV: bandas para la pantalla
    static int latency() { return N; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; fft.init (N); win.resize (N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (2 * (float) kPi * (float) i / (float) N));
        mixS.setTime (0.05, fs); wetS.setTime (0.03, fs); fCfg = -1; reset();
        for (int b = 0; b <= NV; ++b) vEdge[(size_t) b] = std::clamp ((int) std::lround (60.0 * std::pow (20000.0 / 60.0, (double) b / NV) / fs * N), 1, B - 1);
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) in[c][i] = out[c][i] = dl[c][i] = 0;
        pos = dpos = hop = 0; frames = 0; mixS.v = 0; wetS.v = 1;
        for (int k = 0; k < B; ++k) { Ps[k] = 0; rS[k] = 0; }
        for (auto& v : vSpec) v = -120; for (auto& v : vRed) v = 0;
    }
    // depth/sharp/sel/mix en %, lo/hi en Hz, hard = modo firme, delta = escuchar lo que se quita
    void set (bool on_, float depth, float sharp, float sel, float lo, float hi, bool hard_, bool delta_, float mix_)
    {
        on = on_; dep = clampf (depth / 100.f, 0, 1); shp = clampf (sharp / 100.f, 0, 1); slc = clampf (sel / 100.f, 0, 1);
        loF = clampf (std::min (lo, hi * 0.8f), 20, 20000); hiF = clampf (std::max (hi, lo * 1.25f), 20, 22000); hard = hard_; delta = delta_; mix = clampf (mix_ / 100.f, 0, 1);
    }
    float getReductionDb() const { return redDb; }         // reducción máxima de ahora (dB, ≥ 0)
    const std::array<float, NV>& spectrumDb() const { return vSpec; }   // nivel de entrada por banda (dB)
    const std::array<float, NV>& reductionDb() const { return vRed; }   // reducción por banda (dB, ≥ 0)
    static float bandFreq (int b) { return (float) (60.0 * std::pow (20000.0 / 60.0, (b + 0.5) / NV)); }

    void process (float* L, float* R, int n)
    {
        const float tgt = on && dep > 0 ? 1.f : 0.f;
        for (int i = 0; i < n; ++i)
        {
            const float mv = mixS.next (tgt), wm = wetS.next (mix), dm = delta ? 1.f : 0.f;
            for (int c = 0; c < 2; ++c)
            {
                float* Xp = c ? R : L; if (! Xp) continue; const float x = Xp[i];
                in[c][pos] = x;
                const float dry = dl[c][dpos]; dl[c][dpos] = x;
                const float wet = out[c][pos]; out[c][pos] = 0;
                const float pm = dry + (wet - dry) * wm;                       // MIX paralelo (alineado)
                const float y = dm > 0 ? dry - pm : pm;                        // DELTA: solo lo que se quita
                Xp[i] = mv <= 0 ? dry : mv >= 1 ? y : dry + (y - dry) * mv;
            }
            dpos = (dpos + 1) % N; pos = (pos + 1) % N;
            if (++hop >= H) { hop = 0; frame (R != nullptr, tgt > 0 || mixS.v > 0); }
        }
        if (tgt <= 0 && mixS.v <= 0) { redDb = 0; for (auto& v : vRed) v = 0; }
    }

private:
    void configure()
    {
        // vecindario ancho (≈ 1 octava) y estrecho (de 1/3 de octava con SHARPNESS 0 a ±1 muestra con 100): mitades en muestras
        const double ww = 1.0, wn = (1.0 - shp) / 3.0;
        for (int k = 0; k < B; ++k)
        {
            const double kk = std::max (1, k);
            wLo[k] = std::max (1, (int) std::floor (kk * std::pow (2.0, -ww / 2))); wHi[k] = std::min (B - 1, (int) std::ceil (kk * std::pow (2.0, ww / 2)));
            const int hn = std::max (1, (int) std::lround (kk * (std::pow (2.0, wn / 2) - 1))); nLo[k] = std::max (1, k - hn); nHi[k] = std::min (B - 1, k + hn);
            const int he = std::max (3, (int) std::lround (kk * (std::pow (2.0, 1.0 / 12) - 1))); eLo[k] = std::max (1, k - he); eHi[k] = std::min (B - 1, k + he);   // envolvente: al menos un armónico de separación
            // rango con bordes suaves (1/3 de octava)
            const double f = k * fs / N, a = std::log2 (std::max (1.0, f) / loF) * 3 + 1, b = std::log2 (hiF / std::max (1.0, f)) * 3 + 1;
            const double t = std::clamp (std::min (a, b), 0.0, 1.0); wRange[k] = (float) (t * t * (3 - 2 * t));
        }
        fCfg = shp; cLo = loF; cHi = hiF; cFs = fs;
    }
    // referencia: promedio en dB de la envolvente a cada lado, SIN la zona del propio pico (así el pico no se esconde a sí mismo).
    // Si un lado es mucho más alto (un «acantilado»: filtro, fin del espectro) manda ese lado, para no inventar resonancias.
    double baseAt (int k) const
    {
        const int g = (eHi[k] - eLo[k]) / 2 + (nHi[k] - nLo[k]) / 2 + 1;
        const int l1 = k - g - 1, r0 = k + g + 1;
        const bool hl = l1 >= wLo[k], hr = r0 <= wHi[k];
        const double Lm = hl ? (cdb[l1 + 1] - cdb[wLo[k]]) / (l1 - wLo[k] + 1) : 0, Rm = hr ? (cdb[wHi[k] + 1] - cdb[r0]) / (wHi[k] - r0 + 1) : 0;
        if (hl && hr) return 0.5 * (Lm + Rm) + 0.5 * std::max (0.0, std::fabs (Lm - Rm) - 6.0);
        if (hl || hr) return hl ? Lm : Rm;
        return (cdb[wHi[k] + 1] - cdb[wLo[k]]) / (wHi[k] - wLo[k] + 1);
    }
    void frame (bool stereo, bool active)
    {
        if (fCfg != shp || cLo != loF || cHi != hiF || cFs != fs) configure();
        const int chs = stereo ? 2 : 1;
        for (int c = 0; c < chs; ++c) { for (int i = 0; i < N; ++i) X[c][i] = in[c][(pos + i) % N] * win[(size_t) i]; fft.forward (X[c]); }
        ++frames;
        float pmax = 0;
        for (int k = 0; k < B; ++k) { float p = 0; for (int c = 0; c < chs; ++c) p += std::norm (X[c][k]); p /= (float) chs; Ps[k] = frames < 2 ? p : 0.5f * Ps[k] + 0.5f * p; pmax = std::max (pmax, Ps[k]); }
        // sumas acumuladas para los promedios de vecindario (en potencia: los picos mandan, los valles entre armónicos no cuentan como resonancia)
        cum[0] = 0; for (int k = 0; k < B; ++k) cum[k + 1] = cum[k] + (double) Ps[k];
        // referencia: envolvente (potencia media en 1/6 de octava, rellena los huecos entre armónicos) promediada en dB sobre ~1 octava:
        // el pico mismo casi no la mueve, así que una resonancia sobresale con su tamaño real
        cdb[0] = 0; for (int k = 0; k < B; ++k) { const double e = (cum[eHi[k] + 1] - cum[eLo[k]]) / (eHi[k] - eLo[k] + 1); cdb[k + 1] = cdb[k] + 10 * std::log10 (e + 1e-20); }
        const float thr = 0.5f + 6.f * slc, slope = hard ? 1.f : 0.8f, cap = 4.f + 14.f * dep, knee = 3.f;
        const float floorP = std::max (pmax * 1e-7f, 1e-12f);                 // lo que está 70 dB por debajo de lo más fuerte no se toca
        const float aK = hard ? 0.75f : 0.45f, rK = 1.f - std::exp (-(float) H / ((hard ? 0.04f : 0.09f) * (float) fs));
        for (int k = 0; k < B; ++k)
        {
            float r = 0;
            if (active && wRange[k] > 0)
            {
                const double pn = (cum[nHi[k] + 1] - cum[nLo[k]]) / (nHi[k] - nLo[k] + 1), base = baseAt (k);
                if (pn > floorP)
                {
                    const float e = (float) (10 * std::log10 (pn) - base), ov = e - thr;
                    r = ov <= -knee / 2 ? 0 : ov < knee / 2 ? (ov + knee / 2) * (ov + knee / 2) / (2 * knee) : ov;
                    r = std::min (cap, r * slope * dep * 2.4f) * wRange[k];
                }
            }
            rS[k] += (r - rS[k]) * (r > rS[k] ? aK : rK);                        // baja rápido, suelta suave
        }
        float mx = 0;
        for (int k = 0; k < B; ++k) { const float a = rS[std::max (0, k - 1)], b = rS[std::min (B - 1, k + 1)]; const float r = 0.25f * a + 0.5f * rS[k] + 0.25f * b; gk[k] = std::pow (10.f, -r / 20); mx = std::max (mx, r); }
        redDb = mx;
        // pantalla
        for (int b = 0; b < NV; ++b)
        {
            const int k0 = vEdge[(size_t) b], k1 = std::max (k0 + 1, vEdge[(size_t) b + 1]); float pp = 0, rr = 0;
            for (int k = k0; k < k1 && k < B; ++k) { pp = std::max (pp, Ps[k]); rr = std::max (rr, -20.f * std::log10 (gk[k])); }
            vSpec[(size_t) b] = 10.f * std::log10 (pp / (float) (N * N / 16) + 1e-14f); vRed[(size_t) b] = rr;
        }
        for (int c = 0; c < chs; ++c)
        {
            for (int k = 0; k < B; ++k) { X[c][k] *= gk[k]; if (k > 0 && k < N / 2) X[c][N - k] = std::conj (X[c][k]); }
            fft.inverse (X[c]);
            for (int i = 0; i < N; ++i) out[c][(pos + i) % N] += X[c][i].real() * win[(size_t) i] * 0.5f;
        }
    }

    double fs = 48000; FFT fft; std::vector<float> win; std::complex<float> X[2][N];
    float in[2][N] {}, out[2][N] {}, dl[2][N] {};
    float Ps[B] {}, rS[B] {}, gk[B] {}, wRange[B] {}; double cum[B + 1] {}, cdb[B + 1] {};
    int wLo[B] {}, wHi[B] {}, nLo[B] {}, nHi[B] {}, eLo[B] {}, eHi[B] {};
    std::array<int, NV + 1> vEdge {}; std::array<float, NV> vSpec {}, vRed {};
    int pos = 0, dpos = 0, hop = 0; long frames = 0;
    bool on = true, hard = false, delta = false; float dep = 0.4f, shp = 0.5f, slc = 0.5f, loF = 1000, hiF = 12000, mix = 1, redDb = 0;
    float fCfg = -1, cLo = 0, cHi = 0; double cFs = 0; Smooth mixS, wetS;
};

} // namespace dn
