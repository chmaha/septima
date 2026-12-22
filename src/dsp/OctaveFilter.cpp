#include "OctaveFilter.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

namespace reverb
{
namespace
{
constexpr int kUnknowns = kOctaves + 1;
constexpr int kGrid = 80;

Biquad peak (double hz, double gainDb, double q, double sampleRate)
{
    const double w = 2 * std::numbers::pi * std::min (hz, 0.46 * sampleRate) / sampleRate;
    const double amp = std::pow (10.0, gainDb / 40);
    const double alpha = std::sin (w) / (2 * q);
    const double a0 = 1 + alpha / amp;
    Biquad s;
    s.b0 = (1 + alpha * amp) / a0;
    s.b1 = -2 * std::cos (w) / a0;
    s.b2 = (1 - alpha * amp) / a0;
    s.a1 = s.b1;
    s.a2 = (1 - alpha / amp) / a0;
    return s;
}

double responseDb (const Biquad& s, double hz, double sampleRate)
{
    const auto z = std::polar (1.0, -2 * std::numbers::pi * hz / sampleRate);
    return 20 * std::log10 (std::abs ((s.b0 + z * (s.b1 + z * s.b2)) / (1.0 + z * (s.a1 + z * s.a2))));
}

using Vector = std::array<double, kUnknowns>;

Vector solve (std::array<Vector, kUnknowns> m, Vector r)
{
    for (int c = 0; c < kUnknowns; ++c)
    {
        int p = c;
        for (int i = c + 1; i < kUnknowns; ++i)
            if (std::abs (m[i][c]) > std::abs (m[p][c])) p = i;
        std::swap (m[c], m[p]);
        std::swap (r[c], r[p]);
        for (int i = c + 1; i < kUnknowns; ++i)
        {
            const double f = m[i][c] / m[c][c];
            for (int j = c; j < kUnknowns; ++j) m[i][j] -= f * m[c][j];
            r[i] -= f * r[c];
        }
    }
    for (int c = kUnknowns - 1; c >= 0; --c)
    {
        for (int j = c + 1; j < kUnknowns; ++j) r[c] -= m[c][j] * r[j];
        r[c] /= m[c][c];
    }
    return r;
}
}

double interpolate (const OctaveCurve& curve, double hz)
{
    const double x = std::clamp (std::log2 (hz / kOctaveHz[0]), 0.0, double (kOctaves - 1));
    const int i = std::min (int (x), kOctaves - 2);
    const double t = x - i;
    const auto at = [&] (int k) { return curve[std::clamp (k, 0, kOctaves - 1)]; };
    const double a = at (i - 1), b = at (i), c = at (i + 1), d = at (i + 2);
    return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

OctaveDesign designOctaveFilter (const OctaveCurve& gainDb, double sampleRate, bool relativeError)
{
    constexpr double q = 1.0, kLargestSectionDb = 120;
    const double top = std::min (20000.0, 0.45 * sampleRate);
    std::array<double, kGrid> hz, target;
    for (int g = 0; g < kGrid; ++g)
    {
        hz[g] = 20 * std::pow (top / 20, g / double (kGrid - 1));
        target[g] = interpolate (gainDb, hz[g]);
    }

    std::array<double, kGrid> weight;
    weight.fill (1);
    if (relativeError)
    {
        double least = 1e9;
        for (double t : target) least = std::min (least, std::abs (t));
        for (int g = 0; g < kGrid; ++g) weight[g] = std::pow (std::max (least, 1e-6) / std::max (std::abs (target[g]), 1e-6), 2);
    }

    Vector x {};
    for (double t : target) x[kOctaves] += t / kGrid;

    for (int pass = 0; pass < 6; ++pass)
    {
        std::array<Vector, kUnknowns> normal {};
        Vector right {};
        for (int g = 0; g < kGrid; ++g)
        {
            Vector row {};
            double now = x[kOctaves];
            for (int k = 0; k < kOctaves; ++k)
            {
                const double r = responseDb (peak (kOctaveHz[k], x[k], q, sampleRate), hz[g], sampleRate);
                const double r2 = responseDb (peak (kOctaveHz[k], x[k] + 0.1, q, sampleRate), hz[g], sampleRate);
                now += r;
                row[k] = (r2 - r) / 0.1;
            }
            row[kOctaves] = 1;
            for (int i = 0; i < kUnknowns; ++i)
            {
                right[i] += weight[g] * row[i] * (target[g] - now);
                for (int j = 0; j < kUnknowns; ++j) normal[i][j] += weight[g] * row[i] * row[j];
            }
        }
        for (int i = 0; i < kOctaves; ++i) normal[i][i] += relativeError ? 0.0005 : 0.02;
        const auto step = solve (normal, right);
        for (int i = 0; i < kUnknowns; ++i) x[i] += step[i];
        for (int i = 0; i < kOctaves; ++i) x[i] = std::clamp (x[i], -kLargestSectionDb, kLargestSectionDb);
    }

    OctaveDesign d;
    d.gain = std::pow (10.0, x[kOctaves] / 20);
    for (int k = 0; k < kOctaves; ++k) d.sections[k] = peak (kOctaveHz[k], x[k], q, sampleRate);
    d.peakDb = -1e9;
    for (int g = 0; g <= 400; ++g)
    {
        const double f = 0.4999 * sampleRate * std::pow (10.0, -4.0 * (1 - g / 400.0));
        double r = x[kOctaves];
        for (const auto& s : d.sections) r += responseDb (s, f, sampleRate);
        d.peakDb = std::max (d.peakDb, r);
    }
    return d;
}
}
