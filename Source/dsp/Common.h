// Donatello Audio Rack — utilidades DSP comunes (sin dependencias: se prueban fuera de JUCE)
#pragma once
#include <cmath>
#include <vector>
#include <array>
#include <algorithm>
#include <cstdint>

namespace dn {

constexpr double kPi = 3.14159265358979323846;
inline float clampf (float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g) { return 20.0 * std::log10 (std::max (g, 1e-12)); }
inline float onePoleCoef (double seconds, double fs) { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }

// Biquad (transpuesta directa II). Fórmulas RBJ idénticas a las de Web Audio, para que suene igual que Donatello.
struct BiquadCoefs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

enum class BqType { LowShelf, HighShelf, Peaking, HighPass, LowPass, BandPass };

inline BiquadCoefs makeBiquad (BqType t, double f0, double fs, double Q, double gainDb)
{
    BiquadCoefs c;
    const double w = 2.0 * kPi * f0 / fs, cw = std::cos (w), sw = std::sin (w);
    const double A = std::pow (10.0, gainDb / 40.0);
    double b0, b1, b2, a0, a1, a2;
    switch (t)
    {
        case BqType::Peaking: { const double al = sw / (2 * Q); b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break; }
        case BqType::LowShelf: { const double al = sw / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
            b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq);
            a0 = (A + 1) + (A - 1) * cw + sq; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sq; break; }
        case BqType::HighShelf: { const double al = sw / 2 * std::sqrt (2.0), sq = 2 * std::sqrt (A) * al;
            b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq);
            a0 = (A + 1) - (A - 1) * cw + sq; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sq; break; }
        case BqType::HighPass: { const double al = sw / (2 * Q); b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break; }
        case BqType::LowPass: { const double al = sw / (2 * Q); b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break; }
        case BqType::BandPass: default: { const double al = sw / (2 * Q); b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break; }
    }
    c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0;
    return c;
}

// Magnitud (dB) de un biquad en una frecuencia: sirve para validar curvas y dibujarlas
inline double biquadMagDb (const BiquadCoefs& c, double f, double fs)
{
    const double w = 2 * kPi * f / fs, c1 = std::cos (w), s1 = -std::sin (w), c2 = std::cos (2 * w), s2 = -std::sin (2 * w);
    const double nr = c.b0 + c.b1 * c1 + c.b2 * c2, ni = c.b1 * s1 + c.b2 * s2, dr = 1 + c.a1 * c1 + c.a2 * c2, di = c.a1 * s1 + c.a2 * s2;
    return 10 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di));
}

struct Biquad
{
    BiquadCoefs c; double z1 = 0, z2 = 0;
    inline float process (float x) { const double y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return (float) y; }
    void reset() { z1 = z2 = 0; }
};

// Suavizado exponencial de un parámetro (sin "zipper")
struct Smooth
{
    float v = 0, k = 0.001f;
    void setTime (double s, double fs) { k = onePoleCoef (s, fs); }
    inline float next (float target) { v += (target - v) * k; return v; }
};

// Generador pseudoaleatorio determinista (mismas colas en tiempo real y exportación)
struct Xorshift
{
    uint32_t s;
    explicit Xorshift (uint32_t seed) : s (seed ? seed : 1u) {}
    inline double next01() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; }
};

// Techo analógico suave a −1 dBFS: nunca supera 0 dBFS (sin clipping digital)
inline float softCeiling (float v)
{
    const float a = std::fabs (v);
    if (a <= 0.89f) return v;
    return (v < 0 ? -1.f : 1.f) * (0.89f + 0.11f * std::tanh ((a - 0.89f) / 0.11f));
}

} // namespace dn
