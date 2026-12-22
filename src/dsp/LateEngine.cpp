#include "LateEngine.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <numeric>

namespace reverb
{
namespace
{

using Vec = float __attribute__ ((vector_size (32)));
constexpr double kDeepestCutDb = 50, kFreezeSeconds = 0.04;

inline Vec load (const float* p)
{
    Vec v;
    std::memcpy (&v, p, sizeof v);
    return v;
}

inline void store (float* p, Vec v)
{
    std::memcpy (p, &v, sizeof v);
}

using Two = double __attribute__ ((vector_size (16)));

inline Two load (const std::array<double, 2>& p)
{
    Two v;
    std::memcpy (&v, p.data(), sizeof v);
    return v;
}

inline void store (std::array<double, 2>& p, Two v)
{
    std::memcpy (p.data(), &v, sizeof v);
}

template <typename Grid>
inline void mix (Grid& rows, int samples)
{
    constexpr float s = 0.17677669529663687f;
    for (int n = 0; n < samples; n += 8)
    {
        for (int i = 0; i < 8; ++i)
        {
            const Vec p = load (&rows[i][n]), q = load (&rows[i + 8][n]), r = load (&rows[i + 16][n]), t = load (&rows[i + 24][n]);
            const Vec a = p + r, b = q + t, c = p - r, d = q - t;
            store (&rows[i][n], a + b);
            store (&rows[i + 8][n], a - b);
            store (&rows[i + 16][n], c + d);
            store (&rows[i + 24][n], c - d);
        }
        for (int k = 0; k < kLines; k += 8)
        {
            Vec v[8];
            for (int i = 0; i < 8; ++i) v[i] = load (&rows[k + i][n]);
            for (int gap : { 4, 2, 1 })
                for (int i = 0; i < 8; ++i)
                    if ((i & gap) == 0)
                    {
                        const Vec x = v[i], y = v[i + gap];
                        v[i] = x + y;
                        v[i + gap] = x - y;
                    }
            for (int i = 0; i < 8; ++i) store (&rows[k + i][n], v[i] * s);
        }
    }
}

inline void turn (Vec (&v)[8])
{
    Vec a[8], b[8];
    for (int i = 0; i < 8; i += 2)
    {
        a[i] = __builtin_shufflevector (v[i], v[i + 1], 0, 8, 1, 9, 4, 12, 5, 13);
        a[i + 1] = __builtin_shufflevector (v[i], v[i + 1], 2, 10, 3, 11, 6, 14, 7, 15);
    }
    for (int i = 0; i < 8; i += 4)
        for (int k = 0; k < 2; ++k)
        {
            b[i + 2 * k] = __builtin_shufflevector (a[i + k], a[i + k + 2], 0, 1, 8, 9, 4, 5, 12, 13);
            b[i + 2 * k + 1] = __builtin_shufflevector (a[i + k], a[i + k + 2], 2, 3, 10, 11, 6, 7, 14, 15);
        }
    for (int i = 0; i < 4; ++i)
    {
        v[i] = __builtin_shufflevector (b[i], b[i + 4], 0, 1, 2, 3, 8, 9, 10, 11);
        v[i + 4] = __builtin_shufflevector (b[i], b[i + 4], 4, 5, 6, 7, 12, 13, 14, 15);
    }
}

template <typename Grid, typename Frames>
inline void toFrames (const Grid& rows, Frames& frames, int samples)
{
    for (int n = 0; n < samples; n += 8)
        for (int i = 0; i < kLines; i += 8)
        {
            Vec v[8];
            for (int k = 0; k < 8; ++k) v[k] = load (&rows[i + k][n]);
            turn (v);
            for (int k = 0; k < 8; ++k) store (&frames[n + k][i], v[k]);
        }
}

template <typename Grid, typename Frames>
inline void toRows (const Frames& frames, Grid& rows, int samples)
{
    for (int n = 0; n < samples; n += 8)
        for (int i = 0; i < kLines; i += 8)
        {
            Vec v[8];
            for (int k = 0; k < 8; ++k) v[k] = load (&frames[n + k][i]);
            turn (v);
            for (int k = 0; k < 8; ++k) store (&rows[i + k][n], v[k]);
        }
}

inline void scale (float* values, const float* by)
{
    for (int k = 0; k < kLines; k += 8) store (values + k, load (values + k) * load (by + k));
}

inline float total (Vec v)
{
    float s = 0;
    for (int i = 0; i < 8; ++i) s += v[i];
    return s;
}

std::array<double, kLines> stratified (Random& random)
{
    std::array<double, kLines> u;
    for (int i = 0; i < kLines; ++i) u[i] = (i + random.uniform()) / kLines;
    for (int i = kLines - 1; i > 0; --i) std::swap (u[i], u[random.next() % (i + 1)]);
    return u;
}

bool isPrime (int n)
{
    if (n < 4) return n > 1;
    if (n % 2 == 0) return false;
    for (int d = 3; d * d <= n; d += 2)
        if (n % d == 0) return false;
    return true;
}

double meanDelay (const std::array<int, kLines>& d)
{
    return std::accumulate (d.begin(), d.end(), 0.0) / kLines;
}
}

// Delay bank

void Tank::DelayBank::prepare (double rate)
{
    room = std::max (room, *std::max_element (delay.begin(), delay.end()));
    fadeLength = int (kFadeSeconds * rate);
    length = ((room + 520) / kBatch + 2) * kBatch;
    stride = std::size_t (length + kBatch + 1023) / 1024 * 1024 + 80;
    data.assign (stride * kLines, 0.0f);
    position = 0;
}

void Tank::DelayBank::reset()
{
    std::fill (data.begin(), data.end(), 0.0f);
    position = 0;
    fadeAt = -1;
}

bool Tank::DelayBank::follow (const std::array<int, kLines>& wanted)
{
    if (fadeAt >= 0 || wanted == delay) return false;
    for (int i = 0; i < kLines; ++i)
    {
        next[i] = std::min (wanted[i], room);
        const float* line = data.data() + stride * std::size_t (i);
        const auto at = [&] (int back) { return line[(position - back + 2 * length) % length]; };
        like[i] = likeness ([&] (int k) { return std::pair (at (delay[i] + 1 + k), at (next[i] + 1 + k)); });
    }
    fadeAt = 0;
    return true;
}

inline void Tank::DelayBank::read (Grid& rows, int n) const
{
    for (int i = 0; i < kLines; ++i)
    {
        const int at = position - delay[i];
        std::memcpy (rows[i].data(), data.data() + stride * std::size_t (i) + (at < 0 ? at + length : at), sizeof rows[i]);
    }
    if (fadeAt < 0) return;
    const float t0 = float (fadeAt) / float (fadeLength), t1 = std::min (1.0f, float (fadeAt + n) / float (fadeLength));
    for (int i = 0; i < kLines; ++i)
    {
        const int at = position - next[i];
        const float* other = data.data() + stride * std::size_t (i) + (at < 0 ? at + length : at);
        const float g0 = fadeLevel (t0, like[i]), g1 = fadeLevel (t1, like[i]);
        const float a = g0 * (1 - t0), b = g0 * t0, da = (g1 * (1 - t1) - a) / float (n), db = (g1 * t1 - b) / float (n);
        for (int k = 0; k < n; ++k) rows[i][k] = (a + da * float (k)) * rows[i][k] + (b + db * float (k)) * other[k];
    }
}

inline void Tank::DelayBank::write (const Grid& rows, int n)
{
    const auto copy = [&] (int at) {
        for (int i = 0; i < kLines; ++i) std::memcpy (data.data() + stride * std::size_t (i) + at, rows[i].data(), sizeof rows[i]);
    };
    if (n == kBatch)
    {
        copy (position);
        if (position == 0) copy (length);
        return;
    }
    for (int i = 0; i < kLines; ++i)
    {
        float* line = data.data() + stride * std::size_t (i);
        std::copy_n (rows[i].data(), n, line + position);
        if (position < kBatch) std::copy_n (rows[i].data(), n, line + length + position);
    }
}

inline void Tank::DelayBank::advance (int n)
{
    position += n;
    if (position == length) position = 0;
    if (fadeAt >= 0 && (fadeAt += n) >= fadeLength)
    {
        delay = next;
        fadeAt = -1;
    }
}

inline void Tank::DelayBank::exchange (Grid& rows, int n)
{
    write (rows, n);
    read (rows, n);
    advance (n);
}

// Filters

void Tank::FilterBank::set (int k, int i, const Biquad& b)
{
    const double size = 4 / (1 - b.a1 + b.a2), g = std::sqrt ((1 + b.a1 + b.a2) / (1 - b.a1 + b.a2)), damp = (1 - b.a2) * size / (2 * g);
    const double high = (b.b0 - b.b1 + b.b2) * size / 4, middle = (b.b0 - b.b2) * size / (2 * g), bottom = (b.b0 + b.b1 + b.b2) * size / (4 * g * g);
    const double first = 1 / (1 + g * (g + damp));
    a1[k][i] = float (first);
    a2[k][i] = float (g * first);
    a3[k][i] = float (g * g * first);
    pass[k][i] = float (high);
    band[k][i] = float (middle - damp * high);
    low[k][i] = float (bottom - high);
}

void Tank::FilterBank::follow (const FilterBank& to, float by)
{
    const auto move = [by] (auto& rows, const auto& wanted) {
        for (std::size_t k = 0; k < kOctaves; ++k)
            for (std::size_t i = 0; i < kLines; ++i) rows[k][i] += by * (wanted[k][i] - rows[k][i]);
    };
    move (a1, to.a1);
    move (a2, to.a2);
    move (a3, to.a3);
    move (pass, to.pass);
    move (band, to.band);
    move (low, to.low);
}

inline void Tank::FilterBank::process (Frames& frames, int count)
{
    for (std::size_t k = 0; k < kOctaves; ++k)
        for (int at = 0; at < kLines; at += 32)
        {
            const Vec g1[4] { load (a1[k].data() + at + 0), load (a1[k].data() + at + 8), load (a1[k].data() + at + 16), load (a1[k].data() + at + 24) }, g2[4] { load (a2[k].data() + at + 0), load (a2[k].data() + at + 8), load (a2[k].data() + at + 16), load (a2[k].data() + at + 24) }, g3[4] { load (a3[k].data() + at + 0), load (a3[k].data() + at + 8), load (a3[k].data() + at + 16), load (a3[k].data() + at + 24) };
            const Vec high[4] { load (pass[k].data() + at + 0), load (pass[k].data() + at + 8), load (pass[k].data() + at + 16), load (pass[k].data() + at + 24) }, middle[4] { load (band[k].data() + at + 0), load (band[k].data() + at + 8), load (band[k].data() + at + 16), load (band[k].data() + at + 24) }, bottom[4] { load (low[k].data() + at + 0), load (low[k].data() + at + 8), load (low[k].data() + at + 16), load (low[k].data() + at + 24) };
            Vec c1[4] { load (s1[k].data() + at + 0), load (s1[k].data() + at + 8), load (s1[k].data() + at + 16), load (s1[k].data() + at + 24) }, c2[4] { load (s2[k].data() + at + 0), load (s2[k].data() + at + 8), load (s2[k].data() + at + 16), load (s2[k].data() + at + 24) };
            for (int n = 0; n < count; ++n)
                for (int i = 0; i < 4; ++i)
                {
                    float* v = frames[std::size_t (n)].data() + at + 8 * i;
                    const Vec in = load (v), rest = in - c2[i];
                    const Vec v1 = g1[i] * c1[i] + g2[i] * rest, rise = g2[i] * c1[i] + g3[i] * rest;
                    store (v, high[i] * in + middle[i] * v1 + bottom[i] * (c2[i] + rise));
                    c1[i] = v1 + v1 - c1[i];
                    c2[i] = c2[i] + (rise + rise);
                }
            for (int i = 0; i < 4; ++i)
            {
                store (s1[k].data() + at + 8 * i, c1[i]);
                store (s2[k].data() + at + 8 * i, c2[i]);
            }
        }
}

// Motion

void Tank::Rotor::advance (double depth, double turnsPerStep, double stray)
{
    for (int i = 0; i < kPairs; ++i)
    {
        double angle = 0;
        for (int k = 0; k < 2; ++k)
        {
            phase[k][i] += (0.6 + stray * (speed[k][i] - 0.6)) * turnsPerStep;
            phase[k][i] -= std::floor (phase[k][i]);
            angle += (k == 0 ? 1 - 0.35 * stray : 0.35 * stray) * std::sin (2 * std::numbers::pi * phase[k][i]);
        }
        angle *= depth * std::numbers::pi;
        cosineStep[i] = (float (std::cos (angle)) - cosine[i]) / kStep;
        sineStep[i] = (float (std::sin (angle)) - sine[i]) / kStep;
    }
}

inline void Tank::Rotor::process (float* v)
{
    for (int i = 0; i < kPairs; i += 8)
    {
        const Vec a = load (v + i), b = load (v + i + kPairs);
        const Vec c = load (cosine.data() + i) + load (cosineStep.data() + i), s = load (sine.data() + i) + load (sineStep.data() + i);
        store (cosine.data() + i, c);
        store (sine.data() + i, s);
        store (v + i, c * a - s * b);
        store (v + i + kPairs, s * a + c * b);
    }
}

inline void Tank::Rotor::apply (float* v) const
{
    for (int i = 0; i < kPairs; i += 8)
    {
        const Vec a = load (v + i), b = load (v + i + kPairs), c = load (cosine.data() + i), s = load (sine.data() + i);
        store (v + i, c * a - s * b);
        store (v + i + kPairs, s * a + c * b);
    }
}

void Tank::setMotion (double depth, double hz)
{
    motionTarget = std::clamp (depth, 0.0, 1.0);
    motionHz = hz;
}

inline double Tank::Chain::process (double x)
{
    x *= gain;
    for (std::size_t k = 0; k < sections.size(); ++k)
    {
        const auto& c = sections[k];
        auto& s = state[k];
        const double y = c.b0 * x + s[0];
        s[0] = c.b1 * x - c.a1 * y + s[1];
        s[1] = c.b2 * x - c.a2 * y;
        x = y;
    }
    return x;
}

void Tank::TwinChain::set (int lane, const OctaveDesign& d)
{
    const auto at = std::size_t (lane);
    gain[at] = d.gain;
    for (std::size_t k = 0; k < sections.size(); ++k)
    {
        auto& c = sections[k];
        const auto& b = d.sections[k];
        c.b0[at] = b.b0;
        c.b1[at] = b.b1;
        c.b2[at] = b.b2;
        c.a1[at] = b.a1;
        c.a2[at] = b.a2;
    }
}

void Tank::TwinChain::follow (const TwinChain& to, double by)
{
    const auto move = [by] (Pair& v, const Pair& wanted) {
        for (std::size_t i = 0; i < 2; ++i) v[i] += by * (wanted[i] - v[i]);
    };
    move (gain, to.gain);
    for (std::size_t k = 0; k < sections.size(); ++k)
    {
        auto& c = sections[k];
        const auto& t = to.sections[k];
        move (c.b0, t.b0);
        move (c.b1, t.b1);
        move (c.b2, t.b2);
        move (c.a1, t.a1);
        move (c.a2, t.a2);
    }
}

inline double Tank::TwinChain::process (double first, double second)
{
    Two x = Two { first, second } * load (gain);
    for (auto& c : sections)
    {
        const Two y = load (c.b0) * x + load (c.s0);
        store (c.s0, load (c.b1) * x - load (c.a1) * y + load (c.s1));
        store (c.s1, load (c.b2) * x - load (c.a2) * y);
        x = y;
    }
    return x[0] + x[1];
}

// Tank

void Tank::plan (double sampleRate, const LateSettings& settings, int side)
{
    rate = sampleRate;
    Random random { settings.seed * 2 + std::uint64_t (side) };

    const auto place = [&] (DelayBank& bank, double maxSeconds) {
        const auto u = stratified (random);
        for (int i = 0; i < kLines; ++i) bank.delay[i] = std::max (1, int (std::lround (u[i] * maxSeconds * rate)));
    };
    for (int k = 0; k < kOnsetStages; ++k) 
    {
        place (onset[k], settings.onsetMs[side][k] * 0.001);
        onset[k].room = int (settings.roomOnsetMs[k] * 0.001 * rate) + 2;
    }
    for (int k = 0; k < kScatterStages; ++k) place (scatter[k], settings.scatterMs * 0.001 * (k + 1) / kScatterStages);

    const auto u = stratified (random);
    std::array<double, kLines> length;
    double sum = 0;
    for (int i = 0; i < kLines; ++i) sum += length[i] = std::pow (settings.delaySpread, u[i]);
    double scatterMean = 0;
    for (const auto& s : scatter) scatterMean += meanDelay (s.delay);
    const double wanted = settings.totalDelaySeconds * rate - scatterMean * kLines;
    std::vector<int> used;
    for (int i = 0; i < kLines; ++i)
    {
        int d = std::max (3, int (std::lround (length[i] / sum * wanted)));
        while (! isPrime (d) || std::find (used.begin(), used.end(), d) != used.end()) ++d;
        used.push_back (d);
        lines.delay[i] = d;
    }
    lines.room = int (*std::max_element (length.begin(), length.end()) / sum * (settings.roomTotalSeconds * rate - scatterMean * kLines)) + 200;
    shortest = std::min (kBatch, *std::min_element (lines.delay.begin(), lines.delay.end()));

    const double midDecay = interpolate (settings.decaySeconds, 1000);
    for (int k = 0; k < kScatterStages; ++k)
    {
        const double mean = meanDelay (scatter[k].delay);
        for (int i = 0; i < kLines; ++i)
            scatterGain[k][i] = float (std::pow (10.0, -3 * (scatter[k].delay[i] - mean) / (midDecay * rate)));
    }

    double headroom = 0;
    for (const auto& stage : scatterGain)
        headroom += 20 * std::log10 (*std::max_element (stage.begin(), stage.end()));

    for (int i = 0; i < kLines; ++i)
    {
        const double seconds = (lines.delay[i] + scatterMean) / rate;
        OctaveCurve db;
        for (int k = 0; k < kOctaves; ++k) db[k] = -60 * seconds / settings.decaySeconds[k];
        const double loudest = *std::max_element (db.begin(), db.end());
        for (auto& v : db) v = std::max (v, loudest - kDeepestCutDb);
        const auto design = designOctaveFilter (db, rate, true);
        const double excess = std::max (0.0, design.peakDb + headroom + 0.0005);
        lineGain[i] = float (design.gain * std::pow (10.0, -excess / 20));
        for (int k = 0; k < kOctaves; ++k) absorption.set (k, i, design.sections[k]);
    }

    double level = std::pow (10.0, settings.levelDb / 20);
    if (settings.normalise)
    {
        double energy = 0;
        for (double hz : { 500.0, 1000.0, 2000.0 })
        {
            const double pass = std::pow (10.0, -6 * settings.totalDelaySeconds / (kLines * interpolate (settings.decaySeconds, hz)));
            energy += (std::pow (settings.onsetLevel[side], 2) * std::pow (10.0, interpolate (settings.onsetToneDb[side], hz) / 10)
                       + pass / (1 - pass) * std::pow (10.0, interpolate (settings.lateToneDb[side], hz) / 10)) / 3;
        }
        level *= std::pow (midDecay / 2, 0.25) / std::sqrt (energy / kLines);
    }
    std::array<float, 2> pathGain;
    for (int i = 0; i < 2; ++i)
    {
        path[i].samples = int (std::lround (settings.pathMs[i][side] * 0.001 * rate));
        pathGain[i] = float (std::pow (10.0, settings.pathDb[i][side] / 20));
    }
    const float in = 1 / std::sqrt (kLines / 2.0f);
    const float out = float (level / std::sqrt (double (kLines)));
    for (int i = 0; i < kLines; ++i)
    {
        inputL[i] = i % 2 == 0 ? in * pathGain[0] * random.sign() : 0.0f;
        inputR[i] = i % 2 == 1 ? in * pathGain[1] * random.sign() : 0.0f;
        output[i] = out * random.sign();
        flip[i] = random.sign();
    }
    roomPath = int (settings.roomPathMs * 0.001 * rate) + 2;
    onsetLevel = float (settings.onsetLevel[side]);
    leadLevel = float (settings.leadLevel[side]);
    leadDelay = std::clamp (int (std::lround (settings.leadMs * 0.001 * sampleRate)), 0, int (leadRing.size()) - 1);

    tone.set (0, designOctaveFilter (settings.onsetToneDb[side], rate));
    tone.set (1, designOctaveFilter (settings.lateToneDb[side], rate));

    rolloff.gain = 1;
    rolloff.sections.clear();
    const auto lowpass = [&] (double hz, double q) {
        const double k = std::tan (std::numbers::pi * std::min (hz, 0.47 * rate) / rate), n = 1 / (1 + k / q + k * k);
        rolloff.sections.push_back ({ k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n });
    };
    lowpass (settings.rolloffHz, 0.5);
    if (settings.secondHz > 0) lowpass (settings.secondHz, 0.7071);
    lowpass (settings.ceilingHz, 0.5412);
    lowpass (settings.ceilingHz, 1.3066);

    for (auto* r : { &onsetRotor, &loopRotor })
        for (int k = 0; k < 2; ++k)
            for (int i = 0; i < Rotor::kPairs; ++i)
            {
                r->phase[k][i] = random.uniform();
                r->speed[k][i] = (k == 0 ? 0.6 : 1.3) * (0.7 + 0.6 * random.uniform());
            }
    setMotion (settings.motion, settings.motionHz);
    onsetTarget = settings.onsetMotion;
    strayTarget = settings.stray;
}

void Tank::prepare (double sampleRate, const LateSettings& settings, int side)
{
    plan (sampleRate, settings, side);
    for (auto& b : onset) b.prepare (rate);
    for (auto& b : scatter) b.prepare (rate);
    lines.prepare (rate);
    for (auto& p : path) p.prepare (roomPath, rate);
    motion = motionTarget;
    onsetMotion = onsetTarget;
    stray = strayTarget;
    reset();
}

// Turning knobs while playing

void Tank::follow (const Tank& to)
{
    target = &to;
    gliding = glideSteps (Rotor::kStep, rate);
    moving = true;
    motionTarget = to.motionTarget;
    motionHz = to.motionHz;
    onsetTarget = to.onsetTarget;
    strayTarget = to.strayTarget;
    for (std::size_t i = 0; i < 2; ++i) path[i].follow (to.path[i].samples);
}

void Tank::approach()
{
    if (gliding > 0)
    {
        const float by = --gliding == 0 ? 1.0f : glideStep (Rotor::kStep, rate);
        absorption.follow (target->absorption, by);
        tone.follow (target->tone, by);
        if (gliding == 0)
        {
            rolloff.sections = target->rolloff.sections;
            output = target->output;
        }
        const auto move = [by] (auto& v, const auto& wanted) {
            for (std::size_t i = 0; i < v.size(); ++i) v[i] += by * (wanted[i] - v[i]);
        };
        move (lineGain, target->lineGain);
        move (inputL, target->inputL);
        move (inputR, target->inputR);
        for (std::size_t k = 0; k < kScatterStages; ++k) move (scatterGain[k], target->scatterGain[k]);
        onsetLevel += by * (target->onsetLevel - onsetLevel);
        leadLevel += by * (target->leadLevel - leadLevel);
    }
    if (rest > 0) --rest;
    if (! moving || rest > 0) return;
    if (turnOf == kOnsetStages)
    {
        lines.follow (target->lines.delay);
        shortest = std::min ({ kBatch, *std::min_element (lines.delay.begin(), lines.delay.end()), *std::min_element (target->lines.delay.begin(), target->lines.delay.end()) });
        turnOf = 0;
        rest = int (3 * kFadeSeconds * rate / Rotor::kStep);
        moving = lines.fadeAt >= 0;
        for (const auto& b : onset) moving = moving || b.fadeAt >= 0;
    }
    else
    {
        onset[std::size_t (turnOf)].follow (target->onset[std::size_t (turnOf)].delay);
        ++turnOf;
    }
}

void Tank::reset()
{
    for (auto& b : onset) b.reset();
    for (auto& b : scatter) b.reset();
    lines.reset();
    leadRing.fill (0);
    countdown = 0;
    held = 0;
    for (auto* r : { &onsetRotor, &loopRotor })
    {
        r->advance (r == &onsetRotor ? motion * onsetMotion : motion, 0, stray);
        for (int i = 0; i < Rotor::kPairs; ++i)
        {
            r->cosine[i] += r->cosineStep[i] * Rotor::kStep;
            r->sine[i] += r->sineStep[i] * Rotor::kStep;
        }
    }
    for (auto& d : path) d.reset();
    rest = turnOf = 0;
    for (auto* s : { &absorption.s1, &absorption.s2 })
        for (auto& row : *s) row.fill (0.0f);
    for (auto& c : tone.sections) c.s0 = c.s1 = {};
    rolloff.state.assign (rolloff.sections.size(), {});
}

double Tank::totalDelaySeconds() const
{
    double samples = std::accumulate (lines.delay.begin(), lines.delay.end(), 0.0);
    for (const auto& s : scatter) samples += std::accumulate (s.delay.begin(), s.delay.end(), 0.0);
    return samples / rate;
}

void Tank::process (const float* inL, const float* inR, float* dest, int numSamples)
{
    alignas (64) Grid feed {}, loop {};
    alignas (64) Frames feedFrames {}, loopFrames {};
    const double fine = glideStep (1, rate);
    for (int done = 0; done < numSamples;)
    {
        if (countdown == 0)
        {
            countdown = Rotor::kStep;
            if (target != nullptr && (gliding > 0 || moving)) approach();
            motion += std::clamp (motionTarget - motion, -0.5 * Rotor::kStep / rate, 0.5 * Rotor::kStep / rate);
            onsetMotion += std::clamp (onsetTarget - onsetMotion, -0.5 * Rotor::kStep / rate, 0.5 * Rotor::kStep / rate);
            stray += std::clamp (strayTarget - stray, -0.5 * Rotor::kStep / rate, 0.5 * Rotor::kStep / rate);
            onsetRotor.advance (motion * onsetMotion, motionHz * Rotor::kStep / rate, stray);
            loopRotor.advance (motion, motionHz * Rotor::kStep / rate, stray);
            const float step = float (Rotor::kStep / (kFreezeSeconds * rate));
            held = std::clamp (held + (frozen ? step : -step), 0.0f, 1.0f);
        }
        const int count = std::min ({ countdown, shortest, numSamples - done });
        countdown -= count;

        std::array<float, kBatch> a {}, b {};
        for (int n = 0; n < count; ++n)
        {
            a[n] = path[0].process (inL[done + n]);
            b[n] = path[1].process (inR[done + n]);
            if (held > 0)
            {
                a[n] *= 1 - held;
                b[n] *= 1 - held;
            }
        }
        for (int i = 0; i < kLines; ++i)
            for (int n = 0; n < kBatch; ++n) feed[i][n] = inputL[i] * a[n] + inputR[i] * b[n];
        std::array<float, kBatch> lead {};
        for (std::size_t k = 0; k < onset.size(); ++k)
        {
            mix (feed, count);
            onset[k].exchange (feed, count);
            if (k == 1 && leadLevel != 0)
                for (int i = 0; i < kLines; ++i)
                    for (int n = 0; n < count; ++n) lead[n] += output[i] * feed[i][n];
        }
        mix (feed, count);
        toFrames (feed, feedFrames, count);

        lines.read (loop, count);
        toFrames (loop, loopFrames, count);

        alignas (64) Frames kept;
        if (held > 0) kept = loopFrames;
        for (int n = 0; n < count; ++n) scale (loopFrames[n].data(), lineGain.data());
        absorption.process (loopFrames, count);

        for (int n = 0; n < count; ++n)
        {
            float* f = feedFrames[n].data();
            float* l = loopFrames[n].data();
            onsetRotor.process (f);
            if (gliding > 0)
            {
                for (std::size_t k = 0; k < rolloff.sections.size(); ++k) glide (rolloff.sections[k], target->rolloff.sections[k], fine);
                for (std::size_t i = 0; i < kLines; ++i) output[i] += float (fine) * (target->output[i] - output[i]);
            }
            alignas (64) std::array<float, kLines> heard;
            const float* tap = l;
            if (held > 0)
            {
                std::copy_n (l, kLines, heard.data());
                for (int i = 0; i < kLines; ++i) l[i] += held * (kept[n][i] - l[i]);
                tap = heard.data();
            }
            loopRotor.process (l);
            if (held > 0) loopRotor.apply (heard.data());

            Vec earlySum {}, lateSum {};
            for (int i = 0; i < kLines; i += 8)
            {
                const Vec g = load (output.data() + i);
                earlySum += g * load (f + i);
                lateSum += g * load (tap + i);
            }
            const float early = total (earlySum), late = total (lateSum);
            leadAt = (leadAt + 1) % int (leadRing.size());
            leadRing[std::size_t (leadAt)] = lead[n];
            dest[done + n] = float (rolloff.process (tone.process (onsetLevel * early + leadLevel * leadRing[std::size_t ((leadAt + int (leadRing.size()) - leadDelay) % int (leadRing.size()))], late)));
            scale (l, flip.data());
        }

        toRows (feedFrames, feed, count);
        toRows (loopFrames, loop, count);
        for (int k = 0; k < kScatterStages; ++k)
        {
            mix (loop, count);
            scatter[k].exchange (loop, count);
            for (int i = 0; i < kLines; ++i)
            {
                float g = scatterGain[std::size_t (k)][i];
                if (held > 0) g += held * (1 - g);
                for (int n = 0; n < kBatch; ++n) loop[i][n] *= g;
            }
        }
        mix (loop, count);
        for (int i = 0; i < kLines; ++i)
            for (int n = 0; n < kBatch; ++n) loop[i][n] += feed[i][n];
        lines.write (loop, count);
        lines.advance (count);
        done += count;
    }
}

// Engine

void LateEngine::plan (double sampleRate, const LateSettings& settings, bool mono)
{
    tanks.resize (mono ? 1 : 2);
    for (std::size_t side = 0; side < tanks.size(); ++side) tanks[side].plan (sampleRate, settings, int (side));
}

void LateEngine::follow (const LateEngine& to)
{
    for (std::size_t i = 0; i < std::min (tanks.size(), to.tanks.size()); ++i) tanks[i].follow (to.tanks[i]);
}

void LateEngine::prepare (double sampleRate, const LateSettings& settings, bool mono)
{
    tanks.resize (mono ? 1 : 2);
    for (std::size_t side = 0; side < tanks.size(); ++side) tanks[side].prepare (sampleRate, settings, int (side));
}

void LateEngine::reset()
{
    for (auto& t : tanks) t.reset();
}

void LateEngine::setMotion (double depth, double hz)
{
    for (auto& t : tanks) t.setMotion (depth, hz);
}

void LateEngine::setFrozen (bool on)
{
    for (auto& t : tanks) t.setFrozen (on);
}

double LateEngine::totalDelaySeconds() const
{
    return tanks[0].totalDelaySeconds();
}

void LateEngine::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    tanks[0].process (inL, inR, outL, numSamples);
    if (tanks.size() > 1)
        tanks[1].process (inL, inR, outR, numSamples);
    else
        std::fill_n (outR, numSamples, 0.0f);
}
}
