// FFT radix-2 compleja (sin dependencias; suficiente para 1024–4096 puntos)
#pragma once
#include <vector>
#include <complex>
#include <cmath>

namespace dn {
class FFT
{
public:
    explicit FFT (int n = 1024) { init (n); }
    void init (int n)
    {
        N = n; rev.resize ((size_t) n); tw.resize ((size_t) n / 2); int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; }
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, (float) (-2 * 3.14159265358979 * i / n));
    }
    void forward (std::complex<float>* x) const { run (x, false); }
    void inverse (std::complex<float>* x) const { run (x, true); const float k = 1.f / (float) N; for (int i = 0; i < N; ++i) x[i] *= k; }
    int size() const { return N; }
private:
    void run (std::complex<float>* x, bool inv) const
    {
        for (int i = 0; i < N; ++i) if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= N; len <<= 1)
        {
            const int step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < len / 2; ++j)
                {
                    auto w = tw[(size_t) (j * step)]; if (inv) w = std::conj (w);
                    const auto u = x[i + j], v = x[i + j + len / 2] * w; x[i + j] = u + v; x[i + j + len / 2] = u - v;
                }
        }
    }
    int N = 0; std::vector<int> rev; std::vector<std::complex<float>> tw;
};
} // namespace dn
