#include "EarlyField.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reverb
{
namespace
{
constexpr double kQuietestDb = -60;
constexpr std::array<std::array<double, kClusters>, 2> kOwnMs { { { 12, 33.5, 63, 95, 130, 162 }, { 12, 33, 63.5, 95.5, 131, 162.5 } } };
constexpr std::array<std::array<double, kClusters>, 2> kCrossMs { { { 23, 50, 77, 115, 147, 180 }, { 23.2, 50.2, 77.2, 115, 147.2, 180.2 } } };

constexpr std::array<std::array<double, 2 * kClusters>, kPatterns> kLevels { {
    { 0, -11.7, -23.2, -35.5, -47.5, -60, -72, -84, -90, -99, -99, -99 },
    { 0, -10.6, -21.2, -32.5, -43.5, -54.9, -65.9, -76.3, -82.4, -97.4, -99, -99 },
    { 0, -9.7, -19.3, -29.6, -39.5, -49.9, -59.2, -70.3, -79, -90, -99, -99 },
    { 0, -8.7, -17.4, -26.5, -35.5, -45, -54.4, -63, -71.3, -80.9, -87, -97 },
    { 0, -7.7, -15.4, -23.5, -31.5, -39.9, -48.4, -55.9, -63.5, -72.5, -78.4, -86 },
    { 0, -6.7, -13.4, -20.5, -27.5, -34.9, -42.4, -49, -55.7, -63.3, -69.3, -75.6 },
    { 0, -5.7, -11.4, -17.5, -23.5, -30, -36.4, -41.9, -47.8, -54.3, -59.1, -65.4 },
    { 0, -4.7, -9.3, -14.5, -19.5, -24.9, -30.4, -34.9, -39.7, -45.3, -49.2, -54.2 },
    { 0, -3.7, -7.4, -11.5, -15.5, -19.9, -24.4, -27.9, -31.8, -36.3, -39.3, -43.2 },
    { 0, -2.7, -5.4, -8.5, -11.5, -14.9, -18.4, -20.9, -23.8, -27.2, -29.2, -32.2 },
    { -12.6, -12.3, 0, -12.1, -24.1, -36.6, -49, -60.5, -71, -83, -93, -99 },
    { -11.6, -11.3, 0, -11.2, -22.1, -33.6, -45, -55.6, -65.3, -77.2, -86, -97 },
    { -10.6, -10.3, 0, -10.2, -20.1, -30.6, -41, -50.5, -60.1, -71.2, -78.9, -89 },
    { -9.6, -9.3, 0, -9.1, -18.1, -27.5, -37, -45.6, -54.2, -64, -71, -80.1 },
    { -8.6, -8.3, 0, -8.2, -16.1, -24.6, -33, -40.6, -48.4, -56.9, -63.6, -72.1 },
    { -7.6, -7.3, 0, -7.2, -14.1, -21.6, -29, -35.5, -42.4, -49.9, -55.8, -62.9 },
    { -6.6, -6.3, 0, -6.2, -12.1, -18.6, -25, -30.6, -36.4, -42.9, -47.8, -53.9 },
    { -5.9, -5.5, 0, -5.4, -9.8, -15.3, -20.7, -25.3, -30.1, -35.6, -39.6, -44.6 },
    { -5.1, -4.7, 0, -4.6, -7.5, -11.9, -16.4, -19.9, -23.8, -28.3, -31.3, -35.3 },
    { -4.3, -3.9, 0, -3.8, -5.3, -8.7, -12.2, -14.7, -17.6, -21.1, -23, -26 },
    { -16.5, -16.2, -7.9, -8, 0, -8.4, -16.9, -24.4, -32.2, -40.8, -47.7, -55.6 },
    { -14.5, -14.2, -6.9, -7, 0, -7.4, -14.9, -21.4, -28.3, -35.8, -41.7, -48.8 },
    { -14.5, -14.2, -5.8, -6, 0, -6.5, -12.9, -18.4, -24.3, -30.7, -35.7, -41.7 },
    { -10.3, -9.9, -5.1, -5.2, 0, -5.6, -10.6, -15.1, -20, -25.5, -29.4, -34.4 },
    { -7.9, -7.6, -4.2, -4.4, 0, -4.8, -8.3, -11.8, -15.6, -20.2, -23.1, -27 },
    { -5.6, -5.3, -3.5, -3.6, 0, -4.1, -6, -8.6, -11.4, -14.9, -16.9, -19.9 },
    { -23.6, -23.4, -15, -15.3, -7.1, -7.7, 0, -7.6, -15.7, -23.8, -30.8, -38.6 },
    { -20.6, -20.4, -13, -13.2, -6.1, -6.6, 0, -6.6, -13.5, -20.9, -26.8, -33.7 },
    { -17.6, -17.4, -11, -11.1, -5.1, -5.5, 0, -5.6, -11.3, -18, -22.8, -28.8 },
    { -14.3, -14, -8.7, -8.9, -4.3, -4.7, 0, -4.7, -9.1, -14.5, -18.5, -23.5 },
    { -11.1, -10.9, -6.5, -6.7, -3.6, -4, 0, -4, -7, -11.4, -14.4, -18.3 },
    { -7.9, -7.7, -4.3, -4.5, -2.9, -3.4, 0, -3.4, -4.8, -8.2, -10.2, -13.1 },
} };

double unevenness (const std::vector<std::pair<double, double>>& burst, double energy)
{
    double miss = 0;
    for (const double centre : { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0 })
    {
        double band = 0;
        for (int k = 0; k < 12; ++k)
        {
            const double w = 2 * std::numbers::pi * centre * std::pow (2.0, (k + 0.5) / 12 - 0.5) * 0.001;
            double re = 0, im = 0;
            for (const auto& [at, level] : burst)
            {
                re += level * std::cos (w * at);
                im -= level * std::sin (w * at);
            }
            band += re * re + im * im;
        }
        const double db = 10 * std::log10 (band / (12 * energy) + 1e-9);
        miss += db * db;
    }
    return miss;
}

double burstDb (double ms)
{
    if (ms < 0) return -17;
    if (ms < 10) return -ms;
    return -10 - 2 * (ms - 10);
}
}

const std::array<double, 2 * kClusters>& patternLevels (int earlySelect)
{
    return kLevels[std::size_t (std::clamp (earlySelect, 0, kPatterns - 1))];
}

void EarlyField::plan (double sampleRate, const FieldSettings& s)
{
    rate = sampleRate;
    const auto& levels = patternLevels (s.pattern);
    std::array<std::vector<std::pair<double, double>>, kClusters> first;
    taps[2][0].clear();
    taps[2][1].clear();
    for (int in = 0; in < 2; ++in)
        for (int out = 0; out < 2; ++out)
        {
            auto& path = taps[std::size_t (in)][std::size_t (out)];
            path.clear();
            const bool cross = in != out;
            for (int c = 0; c < kClusters; ++c)
            {
                const double db = levels[std::size_t (2 * c + cross)];
                if (db < kQuietestDb) continue;
                Random random { s.seeds[std::size_t (c)][std::size_t (2 * in + out)] * 0x10001 + std::uint64_t (in * 64 + out * 32 + c) };
                random.next();
                std::vector<std::pair<double, double>> burst, best;
                double energy = 0, bestEnergy = 0, bestMiss = 1e300;
                const bool shared = s.jitterMs > 0 && s.bassShare <= 0 && in == 1 && out == 1 && ! first[std::size_t (c)].empty();
                if (shared)
                {
                    for (const auto& [at, level] : first[std::size_t (c)])
                    {
                        const double nudge = 2 * (random.uniform() + random.uniform() + random.uniform() - 1.5);
                        best.push_back ({ at + s.jitterMs * nudge, level });
                        bestEnergy += level * level;
                    }
                }
                for (int draw = 0; draw < (shared ? 0 : s.draws); ++draw)
                {
                    burst.clear();
                    energy = 0;
                    for (double ms = -5.5; ms < 20; ms += (ms < 11 ? 0.21 : 0.36) * s.burstMs)
                    {
                        const double at = ms + 0.2 * s.burstMs * random.uniform();
                        const double level = std::pow (10.0, burstDb (at) / 20) * (0.7 + 0.6 * random.uniform());
                        burst.push_back ({ at, level * random.sign() });
                        energy += level * level;
                    }
                    const double miss = s.draws > 1 ? unevenness (burst, energy) : 0;
                    if (miss < bestMiss)
                    {
                        bestMiss = miss;
                        best = burst;
                        bestEnergy = energy;
                    }
                }
                if (in == 0 && out == 0) first[std::size_t (c)] = best;
                const double start = (cross ? kCrossMs : kOwnMs)[std::size_t (in)][std::size_t (c)];
                const double g = std::pow (10.0, db / 20) / std::sqrt (bestEnergy);
                const auto place = [&] (double at) { return std::max (0, int (std::lround ((start * s.stretch + at) * 0.001 * rate))); };
                for (const auto& [at, level] : best) path.push_back ({ place (at), float (level * g) });
                if (s.bassShare > 0 && in == 1 && out == 1)
                {
                    auto& split = taps[2][1];
                    double copied = 0;
                    for (const auto& [at, level] : first[std::size_t (c)]) copied += level * level;
                    const double h = std::pow (10.0, db / 20) / std::sqrt (std::max (copied, 1e-30));
                    for (const auto& [at, level] : first[std::size_t (c)])
                    {
                        const double nudge = 2 * (random.uniform() + random.uniform() + random.uniform() - 1.5);
                        split.push_back ({ place (at + s.jitterMs * nudge), float (s.bassShare * level * h) });
                    }
                    for (const auto& [at, level] : best) split.push_back ({ place (at), float (-s.bassShare * level * g) });
                }
            }
            std::sort (path.begin(), path.end(), [] (const Tap& a, const Tap& b) { return a.delay < b.delay; });
        }
    std::sort (taps[2][1].begin(), taps[2][1].end(), [] (const Tap& a, const Tap& b) { return a.delay < b.delay; });
    {
        const double k = std::tan (std::numbers::pi * std::min (s.bassHz, 0.47 * rate) / rate), q = 0.7071, n = 1 / (1 + k / q + k * k);
        bassSplit.c = { k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n };
    }

    smear = float (s.smear);
    gain = std::pow (10.0, s.levelDb / 20);
    for (std::size_t out = 0; out < 2; ++out)
    {
        auto& f = filters[out];
        f.clear();
        const auto lowpass = [&] (double hz, double q) {
            const double k = std::tan (std::numbers::pi * std::min (hz, 0.47 * rate) / rate), n = 1 / (1 + k / q + k * k);
            f.push_back ({ { k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n } });
        };
        lowpass (s.rolloffHz, s.rolloffQ);
        if (s.secondRatio > 0) lowpass (s.rolloffHz * s.secondRatio, 0.7071);
        const auto tone = designOctaveFilter (s.toneDb, rate);
        for (const auto& b : tone.sections) f.push_back ({ b });
        f[0].c.b0 *= tone.gain;
        f[0].c.b1 *= tone.gain;
        f[0].c.b2 *= tone.gain;
    }
}

void EarlyField::prepare (double sampleRate, const FieldSettings& s)
{
    plan (sampleRate, s);
    int size = 1;
    while (size <= int (0.206 * std::max (1.0, s.stretch) * rate)) size *= 2;
    mask = size - 1;
    for (auto& h : history) h.assign (std::size_t (size + kStep), 0.0f);
    for (std::size_t out = 0; out < 2; ++out)
    {
        smears[out][0].data.assign (std::size_t (std::max (1.0, (out == 0 ? 0.37 : 0.41) * 0.001 * rate)), 0.0f);
        smears[out][1].data.assign (std::size_t (std::max (1.0, (out == 0 ? 0.83 : 0.77) * 0.001 * rate)), 0.0f);
    }
    reset();
}

void EarlyField::follow (EarlyField& to)
{
    target = &to;
    gliding = glideSteps (kStep, rate);
    if (to.taps == taps) return;
    std::swap (nextTaps, to.taps);
    fade = 0;
}

void EarlyField::approach()
{
    const double by = --gliding == 0 ? 1.0 : glideStep (kStep, rate);
    if (gliding == 0)
        for (std::size_t out = 0; out < 2; ++out)
            for (std::size_t k = 0; k < filters[out].size(); ++k) filters[out][k].c = target->filters[out][k].c;
    smear += float (by) * (target->smear - smear);
    gain += by * (target->gain - gain);
}

void EarlyField::reset()
{
    for (auto& h : history) std::fill (h.begin(), h.end(), 0.0f);
    for (auto& o : smears)
        for (auto& s : o)
        {
            std::fill (s.data.begin(), s.data.end(), 0.0f);
            s.position = 0;
        }
    for (auto& o : filters)
        for (auto& s : o) s.s1 = s.s2 = 0;
    bassSplit.s1 = bassSplit.s2 = 0;
    position = countdown = 0;
    if (fade >= 0) std::swap (taps, nextTaps);
    fade = -1;
}

void EarlyField::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    const std::array<const float*, 2> in { inL, inR };
    const std::array<float*, 2> dest { outL, outR };
    const double fine = glideStep (1, rate);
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
                history[i][std::size_t (at)] = in[i][done + k];
                if (at < kStep) history[i][std::size_t (at + mask + 1)] = in[i][done + k];
            }
        for (std::size_t out = 0; out < 2; ++out)
        {
            alignas (32) std::array<float, kStep> sum {};
            for (std::size_t i = 0; i < 2; ++i)
            {
                const float* h = history[i].data();
                for (const auto& t : taps[i][out])
                {
                    const float* x = h + ((position - t.delay) & mask);
                    const float g = t.gain;
                    for (int k = 0; k < kStep; ++k) sum[std::size_t (k)] += g * x[k];
                }
            }
            const auto through = [&] (const std::vector<Tap>& list, std::size_t from, std::array<float, kStep>& into) {
                const float* h = history[from].data();
                for (const auto& t : list)
                {
                    const float* x = h + ((position - t.delay) & mask);
                    for (int k = 0; k < kStep; ++k) into[std::size_t (k)] += t.gain * x[k];
                }
            };
            const bool split = out == 1 && (! taps[2][1].empty() || (fade >= 0 && ! nextTaps[2][1].empty()));
            alignas (32) std::array<float, kStep> low {};
            if (split) through (taps[2][1], 1, low);
            if (fade >= 0)
            {
                alignas (32) std::array<float, kStep> other {}, otherLow {};
                for (std::size_t i = 0; i < 2; ++i) through (nextTaps[i][out], i, other);
                if (split) through (nextTaps[2][1], 1, otherLow);
                const float step = float (1 / (kFadeSeconds * rate));
                for (int k = 0; k < n; ++k)
                {
                    const float f = smooth (fade + step * float (k + 1));
                    sum[std::size_t (k)] += f * (other[std::size_t (k)] - sum[std::size_t (k)]);
                    low[std::size_t (k)] += f * (otherLow[std::size_t (k)] - low[std::size_t (k)]);
                }
            }
            if (split)
                for (int k = 0; k < n; ++k) sum[std::size_t (k)] += float (bassSplit.process (low[std::size_t (k)]));
            for (int k = 0; k < n; ++k)
            {
                float x = sum[std::size_t (k)];
                for (auto& s : smears[out]) x = s.process (x, smear);
                double y = x;
                if (gliding > 0)
                    for (std::size_t f = 0; f < filters[out].size(); ++f) glide (filters[out][f].c, target->filters[out][f].c, fine);
                for (auto& f : filters[out]) y = f.process (y);
                dest[out][done + k] = float (gain * y);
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
