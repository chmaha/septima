#pragma once

#include "LiveDelay.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reverb
{
inline constexpr int kClusters = 6;
inline constexpr int kPatterns = 32;

const std::array<double, 2 * kClusters>& patternLevels (int earlySelect);

struct FieldSettings
{
    int pattern = 13;
    double stretch = 1;
    double burstMs = 1;
    double smear = 0.35;
    double rolloffHz = 10800;
    double rolloffQ = 0.5;
    double secondRatio = 0;
    double levelDb = 0;
    int draws = 1;
    double jitterMs = 0;
    double bassShare = 0;
    double bassHz = 250;
    OctaveCurve toneDb {};
    std::array<std::array<std::uint64_t, 4>, kClusters> seeds {};
};

class EarlyField
{
public:
    void plan (double sampleRate, const FieldSettings& settings);
    void prepare (double sampleRate, const FieldSettings& settings);
    void follow (EarlyField& next);
    bool fading() const { return fade >= 0; }
    void reset();
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    static constexpr int kStep = 32;
    static constexpr int kSmears = 2;

    struct Tap
    {
        int delay;
        float gain;
        bool operator== (const Tap&) const = default;
    };

    struct Section
    {
        Biquad c;
        double s1 = 0, s2 = 0;
        double process (double x)
        {
            const double y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2;
            s2 = c.b2 * x - c.a2 * y;
            return y;
        }
    };

    struct Smear
    {
        std::vector<float> data;
        std::size_t position = 0;
        float process (float x, float g)
        {
            const float d = data[position], v = x + g * d;
            data[position] = v;
            if (++position == data.size()) position = 0;
            return d - g * v;
        }
    };

    std::array<std::array<std::vector<Tap>, 2>, 3> taps, nextTaps;
    Section bassSplit;
    double rate = 48000;
    float fade = -1;
    int gliding = 0, countdown = 0;
    const EarlyField* target = nullptr;
    void approach();
    std::array<std::vector<float>, 2> history;
    int mask = 0, position = 0;
    float smear = 0;
    double gain = 1;
    std::array<std::array<Smear, kSmears>, 2> smears;
    std::array<std::vector<Section>, 2> filters;
};
}
