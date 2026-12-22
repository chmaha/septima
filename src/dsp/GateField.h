#pragma once

#include "LiveDelay.h"

#include <array>
#include <vector>

namespace reverb
{
struct GateSettings
{
    double size = 7, rolloffHz = 6000, levelDb = 0, vlfCutDb = -20;
};

class GateField
{
public:
    void plan (double sampleRate, const GateSettings& settings);
    void prepare (double sampleRate, const GateSettings& settings);
    void follow (GateField& next);
    bool fading() const { return fade >= 0; }
    void reset();
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    static constexpr int kStep = 32;
    struct Tap
    {
        int delay;
        float gain;
        int source = 0;
        bool operator== (const Tap&) const = default;
    };
    std::array<std::array<std::vector<Tap>, 2>, 2> taps, nextTaps;
    double rate = 48000;
    float fade = -1;
    int gliding = 0, countdown = 0;
    const GateField* target = nullptr;
    void approach();
    std::array<std::array<std::vector<float>, 2>, 2> history;
    std::array<Biquad, 2> smile;
    std::array<std::array<std::array<double, 2>, 2>, 2> smileState {};
    int mask = 0, position = 0;
    std::array<Biquad, 3> filters;
    std::array<std::array<std::array<double, 2>, 3>, 2> state {};
};
}
