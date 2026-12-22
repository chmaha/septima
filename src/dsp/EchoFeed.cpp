#include "EchoFeed.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace reverb
{
void EchoFeed::plan (double sampleRate, const EchoSettings& s)
{
    rate = sampleRate;
    active = s.on();
    const double amount = std::clamp (s.modulation / 10, 0.0, 1.0);
    depth = 0.0018 * rate * amount;
    drift = std::clamp ((amount - 0.35) / 0.3, 0.0, 1.0);

    Random random { 4711 };
    for (int i = 0; i < 2 * kVoices; ++i)
    {
        auto& v = voices[std::size_t (i)];
        const double spread = 0.012 + 0.12 * s.ms * 0.001;
        v.in = i % 2;
        v.out = (i / 2) % 4 == 3 ? 1 - v.in : v.in;
        v.samples = (s.ms * 0.001 + spread * ((i / 2 + random.uniform()) / kVoices)) * rate;
        v.gain = float (active ? std::pow (10.0, s.db / 20) / std::sqrt (double (kVoices)) : 0.0) * random.sign();
        v.phase = random.uniform();
        v.speed = (0.25 + 0.5 * amount) * (0.8 + 0.4 * random.uniform()) / rate;
        v.second = random.uniform();
        v.secondSpeed = (0.7 + 0.9 * amount) * (0.6 + 0.8 * random.uniform()) / rate;
    }
    const double k = std::tan (std::numbers::pi * std::min (s.rolloffHz, 0.45 * rate) / rate), q = 0.7071, n = 1 / (1 + k / q + k * k);
    lowpass = { k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n };
}

void EchoFeed::prepare (double sampleRate, const EchoSettings& s)
{
    plan (sampleRate, s);
    int size = 1;
    while (size < int (1.3 * rate) + 64) size *= 2;
    mask = size - 1;
    for (auto& h : history) h.assign (std::size_t (size), 0.0f);
    reset();
}

void EchoFeed::follow (const EchoFeed& to)
{
    target = &to;
    gliding = glideSteps (32, rate);
    active = active || to.active;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        voices[i].speed = to.voices[i].speed;
        voices[i].secondSpeed = to.voices[i].secondSpeed;
    }
}

void EchoFeed::approach()
{
    const double by = --gliding == 0 ? 1.0 : glideStep (32, rate);
    depth += by * (target->depth - depth);
    drift += by * (target->drift - drift);
    glide (lowpass, target->lowpass, by);
    bool same = true;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        voices[i].gain += float (by) * (target->voices[i].gain - voices[i].gain);
        same = same && voices[i].samples == target->voices[i].samples;
    }
    if (fade < 0 && ! same)
    {
        for (std::size_t i = 0; i < voices.size(); ++i) voices[i].next = target->voices[i].samples;
        fade = 0;
    }
    if (gliding == 0 && fade >= 0) gliding = 1;
    if (gliding == 0) active = target->active;
}

void EchoFeed::reset()
{
    for (auto& h : history) std::fill (h.begin(), h.end(), 0.0f);
    state = {};
    position = countdown = 0;
    if (fade >= 0)
        for (auto& v : voices) v.samples = v.next;
    fade = -1;
}

void EchoFeed::add (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    const std::array<const float*, 2> in { inL, inR };
    const std::array<float*, 2> dest { outL, outR };
    const float step = float (1 / (kFadeSeconds * rate));
    for (int n = 0; n < numSamples; ++n)
    {
        if (countdown-- == 0)
        {
            countdown = 31;
            if (gliding > 0) approach();
        }
        for (std::size_t i = 0; i < 2; ++i)
        {
            auto& s = state[i];
            const double x = in[i][n], y = lowpass.b0 * x + s[0];
            s[0] = lowpass.b1 * x - lowpass.a1 * y + s[1];
            s[1] = lowpass.b2 * x - lowpass.a2 * y;
            history[i][std::size_t (position)] = float (y);
        }
        if (! active)
        {
            position = (position + 1) & mask;
            continue;
        }
        for (auto& v : voices)
        {
            double wander = 0;
            if (depth > 0)
            {
                v.phase += v.speed;
                v.second += v.secondSpeed;
                v.phase -= std::floor (v.phase);
                v.second -= std::floor (v.second);
                wander = depth * ((1 - 0.5 * drift) * std::sin (2 * std::numbers::pi * v.phase) + 0.5 * drift * std::sin (2 * std::numbers::pi * v.second));
            }
            const auto& h = history[std::size_t (v.in)];
            const auto tap = [&] (double delay) {
                const int whole = int (delay);
                const float t = float (delay - whole);
                const auto at = [&] (int k) { return h[std::size_t ((position - whole - k) & mask)]; };
                const float a = at (-1), b = at (0), c = at (1), d = at (2);
                return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
            };
            float y = tap (v.samples + wander);
            if (fade >= 0) y += fade * (tap (v.next + wander) - y);
            dest[std::size_t (v.out)][n] += v.gain * y;
        }
        if (fade >= 0 && (fade += step) >= 1)
        {
            for (auto& v : voices) v.samples = v.next;
            fade = -1;
        }
        position = (position + 1) & mask;
    }
}
}
