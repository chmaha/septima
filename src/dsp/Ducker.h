#pragma once

#include <algorithm>
#include <cmath>

namespace reverb
{
struct DuckSettings
{
    bool on = false;
    double thresholdDb = -30, ratio = 3, attackMs = 10, releaseMs = 250;
};

class Ducker
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        reset();
    }

    void reset()
    {
        level = 0;
        reduction = 0;
    }

    void process (const float* key, float* gain, int numSamples, const DuckSettings& s)
    {
        const double hold = std::exp (-1 / (0.012 * rate));
        const double attack = 1 - std::exp (-1 / (0.001 * s.attackMs * rate)), release = 1 - std::exp (-1 / (0.001 * s.releaseMs * rate));
        const double slope = 1 - 1 / s.ratio;
        for (int i = 0; i < numSamples; ++i)
        {
            level = std::max (double (std::abs (key[i])), level * hold);
            double wanted = 0;
            if (s.on && level > 1e-6)
            {
                const double over = 20 * std::log10 (level) - s.thresholdDb;
                wanted = slope * (over <= -kKnee ? 0.0 : over >= kKnee ? over : (over + kKnee) * (over + kKnee) / (4 * kKnee));
            }
            reduction += (wanted > reduction ? attack : release) * (wanted - reduction);
            gain[i] = reduction < 1e-4 ? 1.0f : float (std::pow (10.0, -reduction / 20));
        }
    }

    double reductionDb() const { return reduction; }

private:
    static constexpr double kKnee = 4;

    double rate = 48000, level = 0, reduction = 0;
};
}
