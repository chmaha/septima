#pragma once

#include "OctaveFilter.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace reverb
{
inline constexpr double kFadeSeconds = 0.04, kGlideSeconds = 0.025;

inline float glideStep (int samples, double rate) { return float (1 - std::exp (-samples / (kGlideSeconds * rate))); }
inline int glideSteps (int samples, double rate) { return int (10 * kGlideSeconds * rate / samples) + 1; }

inline void glide (Biquad& c, const Biquad& to, double by)
{
    c.b0 += by * (to.b0 - c.b0);
    c.b1 += by * (to.b1 - c.b1);
    c.b2 += by * (to.b2 - c.b2);
    c.a1 += by * (to.a1 - c.a1);
    c.a2 += by * (to.a2 - c.a2);
}

inline float smooth (float t)
{
    t = std::clamp (t, 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

template <typename Read>
float likeness (Read read)
{
    double xx = 1e-20, yy = 1e-20, xy = 0, lxx = 1e-20, lyy = 1e-20, lxy = 0, lx = 0, ly = 0;
    for (int k = 0; k < 256; ++k)
    {
        const auto [x, y] = read (2 * k);
        lx += 0.12 * (x - lx);
        ly += 0.12 * (y - ly);
        xx += double (x) * x;
        yy += double (y) * y;
        xy += double (x) * y;
        lxx += lx * lx;
        lyy += ly * ly;
        lxy += lx * ly;
    }
    return float (std::clamp (std::max (xy / std::sqrt (xx * yy), lxy / std::sqrt (lxx * lyy)), 0.0, 1.0));
}

inline float fadeLevel (float t, float like)
{
    return 1 / std::sqrt (t * t + (1 - t) * (1 - t) + 2 * like * t * (1 - t));
}

class LiveDelay
{
public:
    int samples = 0;

    void prepare (int most, double rate)
    {
        std::size_t size = 1;
        while (size < std::size_t (std::max (most, samples) + 600)) size *= 2;
        data.assign (size, 0.0f);
        step = float (1 / (kFadeSeconds * rate));
        reset();
    }

    void reset()
    {
        std::fill (data.begin(), data.end(), 0.0f);
        position = 0;
        wanted = next = samples;
        fade = -1;
    }

    void follow (int to) { wanted = std::clamp (to, 0, int (data.size()) - 600); }

    float process (float x)
    {
        data[position & (data.size() - 1)] = x;
        float y = at (samples);
        if (fade < 0 && wanted != samples)
        {
            next = wanted;
            like = likeness ([&] (int k) { return std::pair (at (samples + k), at (next + k)); });
            fade = 0;
        }
        if (fade >= 0)
        {
            fade = std::min (1.0f, fade + step);
            y = fadeLevel (fade, like) * ((1 - fade) * y + fade * at (next));
            if (fade >= 1)
            {
                samples = next;
                fade = -1;
            }
        }
        ++position;
        return y;
    }

private:
    std::vector<float> data;
    std::size_t position = 0;
    int next = 0, wanted = 0;
    float fade = -1, step = 0, like = 0;

    float at (int back) const { return data[(position - std::size_t (back)) & (data.size() - 1)]; }
};
}
