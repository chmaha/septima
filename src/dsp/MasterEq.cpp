#include "MasterEq.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reverb
{
namespace
{
constexpr double kPi = std::numbers::pi;

struct Prototype
{
    double n2, n1, n0, d2, d1, d0;
    double poleScale;
};

Prototype prototype (const EqBand& e)
{
    const double a = std::pow (10.0, e.db / 40), r = std::sqrt (a), q = std::max (0.1, e.q);
    switch (e.curve)
    {
        case Curve::lowCut: return { 1, 0, 0, 1, 1 / q, 1, 1 };
        case Curve::highCut: return { 0, 0, 1, 1, 1 / q, 1, 1 };
        case Curve::bell: return { 1, a / q, 1, 1, 1 / (a * q), 1, 1 };
        case Curve::lowShelf: return { a, a * r / q, a * a, a, r / q, 1, 1 / r };
        default: return { a * a, a * r / q, a, 1, r / q, a, r };
    }
}
}

double analogPower (const EqBand& e, double hz)
{
    const auto p = prototype (e);
    const double w = hz / e.hz, w2 = w * w;
    const double n = std::pow (p.n0 - p.n2 * w2, 2) + p.n1 * p.n1 * w2, d = std::pow (p.d0 - p.d2 * w2, 2) + p.d1 * p.d1 * w2;
    return n / d;
}

Biquad matchedBiquad (const EqBand& band, double rate)
{
    const bool mirrored = band.curve == Curve::highShelf ? band.db > 0 : (band.curve == Curve::bell || band.curve == Curve::lowShelf) && band.db < 0;
    if (mirrored)
    {
        auto opposite = band;
        opposite.db = -band.db;
        const auto m = matchedBiquad (opposite, rate);
        return { 1 / m.b0, m.a1 / m.b0, m.a2 / m.b0, m.b1 / m.b0, m.b2 / m.b0 };
    }
    auto e = band;
    e.hz = std::min (e.hz, 0.49 * rate);
    const auto p = prototype (e);
    const double pole = std::min (2 * kPi * e.hz * p.poleScale / rate, 0.98 * kPi);
    const double damping = 0.5 * p.d1 / std::sqrt (p.d2 * p.d0);
    const double decay = std::exp (-damping * pole);
    Biquad c;
    c.a1 = damping <= 1 ? -2 * decay * std::cos (std::sqrt (1 - damping * damping) * pole) : -2 * decay * std::cosh (std::sqrt (damping * damping - 1) * pole);
    c.a2 = decay * decay;

    const double a0 = std::pow (1 + c.a1 + c.a2, 2), a1 = std::pow (1 - c.a1 + c.a2, 2), a2 = -4 * c.a2;
    const double match = std::min (e.hz, 0.4 * rate), s = std::pow (std::sin (kPi * match / rate), 2);
    const double f0 = 1 - s, f1 = s, f2 = 4 * f0 * f1;
    const double b0 = a0 * analogPower (e, 0), b1 = a1 * analogPower (e, rate / 2);
    const double b2 = (analogPower (e, match) * (a0 * f0 + a1 * f1 + a2 * f2) - b0 * f0 - b1 * f1) / f2;
    const double w = 0.5 * (std::sqrt (b0) + std::sqrt (b1));
    c.b0 = 0.5 * (w + std::sqrt (std::max (0.0, w * w + b2)));
    c.b1 = 0.5 * (std::sqrt (b0) - std::sqrt (b1));
    c.b2 = w - c.b0;
    return c;
}

double biquadPower (const Biquad& c, double hz, double rate)
{
    const double w = 2 * kPi * hz / rate, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double n = std::pow (c.b0 + c.b1 * c1 + c.b2 * c2, 2) + std::pow (c.b1 * s1 + c.b2 * s2, 2);
    const double d = std::pow (1 + c.a1 * c1 + c.a2 * c2, 2) + std::pow (c.a1 * s1 + c.a2 * s2, 2);
    return n / d;
}

double responseDb (const EqSettings& settings, double hz, double rate)
{
    double db = 0;
    for (const auto& b : settings)
        if (b.on) db += 10 * std::log10 (std::max (1e-12, biquadPower (matchedBiquad (b, rate), hz, rate)));
    return db;
}

void MasterEq::prepare (double sampleRate, int channels)
{
    rate = sampleRate;
    glide = 1 - std::exp (-kStep / (0.02 * rate));
    for (auto& b : bands) b.state.assign (std::size_t (channels), {});
    reset();
}

void MasterEq::reset()
{
    for (auto& b : bands)
    {
        std::fill (b.state.begin(), b.state.end(), std::array<double, 2> {});
        b.running = false;
        b.amount = 0;
    }
}

void MasterEq::process (float* const* data, int channels, int numSamples, const EqSettings& settings)
{
    for (int k = 0; k < kEqBands; ++k)
    {
        auto& b = bands[std::size_t (k)];
        const auto& want = settings[std::size_t (k)];
        if (! want.on && ! b.running) continue;
        if (! b.running)
        {
            b.hz = want.hz;
            b.q = want.q;
            b.db = want.db;
            b.running = true;
            b.now = matchedBiquad (want, rate);
            b.target = want;
            std::fill (b.state.begin(), b.state.end(), std::array<double, 2> {});
        }
        for (int done = 0; done < numSamples;)
        {
            const int n = std::min (kStep, numSamples - done);
            const bool still = b.target == want && std::abs (b.hz / want.hz - 1) < 1e-6 && std::abs (b.db - want.db) < 1e-6 && std::abs (b.q - want.q) < 1e-6;
            Biquad step;
            if (still)
                step = { 0, 0, 0, 0, 0 };
            else
            {
                b.hz *= std::pow (want.hz / b.hz, glide);
                b.q += glide * (want.q - b.q);
                b.db += glide * (want.db - b.db);
                b.target = want;
                const auto next = matchedBiquad ({ want.curve, b.hz, b.q, b.db, true }, rate);
                step = { (next.b0 - b.now.b0) / n, (next.b1 - b.now.b1) / n, (next.b2 - b.now.b2) / n, (next.a1 - b.now.a1) / n, (next.a2 - b.now.a2) / n };
            }
            const double from = b.amount, to = from + glide * ((want.on ? 1 : 0) - from), mixStep = (to - from) / n;
            for (int c = 0; c < channels; ++c)
            {
                auto f = b.now;
                auto& s = b.state[std::size_t (c)];
                double m = from;
                float* x = data[c] + done;
                for (int i = 0; i < n; ++i)
                {
                    f.b0 += step.b0;
                    f.b1 += step.b1;
                    f.b2 += step.b2;
                    f.a1 += step.a1;
                    f.a2 += step.a2;
                    m += mixStep;
                    const double in = x[i], y = f.b0 * in + s[0];
                    s[0] = f.b1 * in - f.a1 * y + s[1];
                    s[1] = f.b2 * in - f.a2 * y;
                    x[i] = float (in + m * (y - in));
                }
            }
            b.now = { b.now.b0 + n * step.b0, b.now.b1 + n * step.b1, b.now.b2 + n * step.b2, b.now.a1 + n * step.a1, b.now.a2 + n * step.a2 };
            b.amount = to;
            done += n;
        }
        if (! want.on && b.amount < 1e-5)
        {
            b.running = false;
            b.amount = 0;
        }
    }
}
}
