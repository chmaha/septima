#include "GateField.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reverb
{
namespace
{
Biquad shelf (double rate, double hz, double db, bool high)
{
    const double a = std::pow (10.0, db / 40), w = 2 * std::numbers::pi * hz / rate, c = std::cos (w), alpha = std::sin (w) / 2 * std::sqrt (2.0), root = 2 * std::sqrt (a) * alpha;
    const double sg = high ? -1 : 1;
    const double a0 = (a + 1) + sg * (a - 1) * c + root;
    return { a * ((a + 1) - sg * (a - 1) * c + root) / a0, sg * 2 * a * ((a - 1) - sg * (a + 1) * c) / a0, a * ((a + 1) - sg * (a - 1) * c - root) / a0, -sg * 2 * ((a - 1) + sg * (a + 1) * c) / a0, ((a + 1) + sg * (a - 1) * c - root) / a0 };
}

double envelopeDb (double ms, double length)
{
    constexpr std::array<double, 9> kBuild { -24.2, -16.4, -12.6, -15.6, -6.5, -2.2, 1.1, -1.0, -1.4 };
    const double early = ms < 90 ? kBuild[std::size_t (ms / 10)] : 0;
    const double fall = 9.744 * std::pow (std::max (0.0, ms - 90) / 217, 1.474);
    const double over = (ms - 37.2 - 0.8426 * length) / 13.37;
    return early - fall - 0.2894 * 13.37 * (over > 30 ? over : std::log1p (std::exp (over)));
}
}

void GateField::plan (double sampleRate, const GateSettings& s)
{
    rate = sampleRate;
    const double length = 31 * std::clamp (s.size, 1.0, 30.0), end = 90 + 0.8426 * length + 200;
    const double step = std::max (0.25, end / 1400);
    const double level = std::pow (10.0, s.levelDb / 20);
    constexpr double onsetMs = 65;
    const double onsetGain = std::pow (10.0, 1.0 / 20);
    smile[0] = shelf (rate, 230, 3, false);
    smile[1] = shelf (rate, std::min (4300.0, 0.4 * rate), 4.5, true);
    for (int in = 0; in < 2; ++in)
        for (int out = 0; out < 2; ++out)
        {
            auto& path = taps[std::size_t (in)][std::size_t (out)];
            path.clear();
            Random random { std::uint64_t (977 + 31 * in + 7 * out) };
            double energy = 0;
            for (double ms = 0; ms < end; ms += ms < length ? step : 2 * step)
            {
                const double at = ms + (ms < length ? 1 : 2) * step * random.uniform();
                const double g = std::pow (10.0, envelopeDb (at, length) / 20) * std::sqrt (ms < length ? 1.0 : 2.0) * (in == out ? 1.0 : 0.9) * (0.6 + 0.8 * random.uniform());
                const int d = int (std::lround ((at + (in == out ? 0 : 4)) * 0.001 * rate));
                const bool lifted = at < onsetMs;
                path.push_back ({ d, float (g * (lifted ? onsetGain : 1.0)) * random.sign(), lifted ? 1 : 0 });
                energy += g * g;
            }
            const float scale = float (level / std::sqrt (energy));
            for (auto& t : path) t.gain *= scale;
        }
    const auto lowpass = [&] (double hz, double q) {
        const double k = std::tan (std::numbers::pi * std::min (hz, 0.45 * rate) / rate), n = 1 / (1 + k / q + k * k);
        return Biquad { k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n };
    };
    filters[0] = lowpass (s.rolloffHz, 0.6);
    filters[1] = lowpass (std::min (3.0 * s.rolloffHz, 20000.0), 0.7071);
    const double w = 2 * std::numbers::pi * 90 / rate, a = std::pow (10.0, (s.vlfCutDb < -20.5 ? 0.0 : std::min (0.0, s.vlfCutDb)) / 40), alpha = std::sin (w) / 2 * std::sqrt (2.0), root = 2 * std::sqrt (a) * alpha, c = std::cos (w);
    const double a0 = (a + 1) + (a - 1) * c + root;
    filters[2] = { a * ((a + 1) - (a - 1) * c + root) / a0, 2 * a * ((a - 1) - (a + 1) * c) / a0, a * ((a + 1) - (a - 1) * c - root) / a0, -2 * ((a - 1) + (a + 1) * c) / a0, ((a + 1) + (a - 1) * c - root) / a0 };
}

void GateField::prepare (double sampleRate, const GateSettings& s)
{
    plan (sampleRate, s);
    int size = 1;
    while (size <= int (0.91 * rate)) size *= 2;
    mask = size - 1;
    for (auto& h : history)
        for (auto& s : h) s.assign (std::size_t (size + kStep), 0.0f);
    reset();
}

void GateField::follow (GateField& to)
{
    target = &to;
    gliding = glideSteps (kStep, rate);
    if (to.taps == taps) return;
    std::swap (nextTaps, to.taps);
    fade = 0;
}

void GateField::approach()
{
    const double by = --gliding == 0 ? 1.0 : glideStep (kStep, rate);
    for (std::size_t k = 0; k < filters.size(); ++k) glide (filters[k], target->filters[k], by);
}

void GateField::reset()
{
    for (auto& h : history)
        for (auto& s : h) std::fill (s.begin(), s.end(), 0.0f);
    state = {};
    smileState = {};
    position = countdown = 0;
    if (fade >= 0) std::swap (taps, nextTaps);
    fade = -1;
}

void GateField::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    const std::array<const float*, 2> in { inL, inR };
    const std::array<float*, 2> dest { outL, outR };
    for (int done = 0; done < numSamples;)
    {
        if (countdown == 0)
        {
            countdown = kStep;
            if (gliding > 0) approach();
        }
        const int n = std::min (countdown, numSamples - done);
        countdown -= n;
        for (std::size_t i = 0; i < 2; ++i)
            for (int k = 0; k < n; ++k)
            {
                const int at = (position + k) & mask;
                const float x = in[i][done + k];
                double y = x;
                for (std::size_t f = 0; f < 2; ++f)
                {
                    auto& s = smileState[i][f];
                    const auto& b = smile[f];
                    const double v = b.b0 * y + s[0];
                    s[0] = b.b1 * y - b.a1 * v + s[1];
                    s[1] = b.b2 * y - b.a2 * v;
                    y = v;
                }
                history[i][0][std::size_t (at)] = x;
                history[i][1][std::size_t (at)] = float (y);
                if (at < kStep)
                {
                    history[i][0][std::size_t (at + mask + 1)] = x;
                    history[i][1][std::size_t (at + mask + 1)] = float (y);
                }
            }
        for (std::size_t out = 0; out < 2; ++out)
        {
            alignas (32) std::array<float, kStep> sum {};
            for (std::size_t i = 0; i < 2; ++i)
                for (const auto& t : taps[i][out])
                {
                    const float* x = history[i][std::size_t (t.source)].data() + ((position - t.delay) & mask);
                    for (int k = 0; k < kStep; ++k) sum[std::size_t (k)] += t.gain * x[k];
                }
            if (fade >= 0)
            {
                alignas (32) std::array<float, kStep> other {};
                for (std::size_t i = 0; i < 2; ++i)
                    for (const auto& t : nextTaps[i][out])
                    {
                        const float* x = history[i][std::size_t (t.source)].data() + ((position - t.delay) & mask);
                        for (int k = 0; k < kStep; ++k) other[std::size_t (k)] += t.gain * x[k];
                    }
                const float step = float (1 / (kFadeSeconds * rate));
                for (int k = 0; k < n; ++k) sum[std::size_t (k)] += smooth (fade + step * float (k + 1)) * (other[std::size_t (k)] - sum[std::size_t (k)]);
            }
            for (int k = 0; k < n; ++k)
            {
                double y = sum[std::size_t (k)];
                for (std::size_t f = 0; f < filters.size(); ++f)
                {
                    auto& s = state[out][f];
                    const auto& b = filters[f];
                    const double v = b.b0 * y + s[0];
                    s[0] = b.b1 * y - b.a1 * v + s[1];
                    s[1] = b.b2 * y - b.a2 * v;
                    y = v;
                }
                dest[out][done + k] = float (y);
            }
        }
        if (fade >= 0 && (fade += float (n / (kFadeSeconds * rate))) >= 1)
        {
            std::swap (taps, nextTaps);
            fade = -1;
        }
        position = (position + n) & mask;
        done += n;
    }
}
}
