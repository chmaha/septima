#pragma once

#include "LiveDelay.h"

#include <array>
#include <vector>

namespace reverb
{
struct EchoSettings
{
    double ms = 250, db = -21, modulation = 0, rolloffHz = 6000;
    bool on() const { return db > -20.5; }
};

class EchoFeed
{
public:
    void plan (double sampleRate, const EchoSettings& settings);
    void prepare (double sampleRate, const EchoSettings& settings);
    void follow (const EchoFeed& next);
    void reset();
    void add (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    static constexpr int kVoices = 8;

    struct Voice
    {
        double samples = 0, next = 0, phase = 0, speed = 0, second = 0, secondSpeed = 0;
        float gain = 0;
        int in = 0, out = 0;
    };

    double rate = 48000, depth = 0, drift = 0;
    bool active = false;
    const EchoFeed* target = nullptr;
    int gliding = 0, countdown = 0;
    float fade = -1;
    void approach();
    std::array<Voice, 2 * kVoices> voices;
    std::array<std::vector<float>, 2> history;
    int mask = 0, position = 0;
    Biquad lowpass;
    std::array<std::array<double, 2>, 2> state {};
};
}
