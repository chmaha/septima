#pragma once

#include "EchoFeed.h"
#include "GateField.h"
#include "M7Laws.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace reverb
{
class Core
{
public:
    static constexpr int kMaxBlock = 256;

    void plan (double sampleRate, const Controls& controls, const Laws& laws = factoryLaws());
    void prepare (double sampleRate, const Controls& controls, const Laws& laws = factoryLaws());
    void follow (Core& next);
    bool fading() const { return early.fading() || gate.fading(); }
    void reset();
    void process (const float* inL, const float* inR, float* earlyL, float* earlyR, float* lateL, float* lateR, int numSamples);
    double ringSeconds() const { return ring; }

private:
    bool gated = false;
    double ring = 1;
    EarlyField early;
    LateEngine late;
    GateField gate;
    EchoFeed echo;
    EngineSettings settings;
    std::array<LiveDelay, 2> preDelay;
};

class M7Reverb
{
public:
    ~M7Reverb();
    void vary (int variant);
    void prepare (double sampleRate, const Controls& controls);
    void change (const Controls& controls, bool fresh = false);
    void collect();
    void reset();
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const float* lateScale = nullptr);

private:
    static constexpr int kSlots = 3;
    struct Slot
    {
        Core core;
        std::unique_ptr<Core> target;
        int generation = 0;
        float input = 0, inputStep = 0, output = 1, outputStep = 0;
        long long left = 0;
    };

    double rate = 48000;
    Laws laws = factoryLaws();
    Controls built;
    std::array<Slot*, kSlots> playing {};
    struct Change
    {
        std::unique_ptr<Core> core;
        int generation = 0;
    };
    int generation = 0;
    std::atomic<Slot*> incoming { nullptr };
    std::atomic<Change*> turned { nullptr };
    Change* held = nullptr;
    std::array<std::atomic<Change*>, 16> spent {};
    std::array<std::atomic<Slot*>, 8> finished {};
    std::atomic<float> earlyWanted { 1 }, lateWanted { 1 };
    float earlyGain = 1, lateGain = 1, earlyGlide = 1, lateGlide = 1;

    void retire (Slot* slot);
    void turn();
    void setMix (const Controls& controls);
};
}
