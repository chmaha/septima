#pragma once

#include "LiveDelay.h"

#include <cstdint>
#include <vector>

namespace reverb
{
inline constexpr int kLines = 32;
inline constexpr int kOnsetStages = 5;
inline constexpr int kScatterStages = 2;

struct LateSettings
{
    OctaveCurve decaySeconds { 2.2, 2.2, 2.2, 2.2, 2.2, 2.2, 2.1, 1.9, 1.5, 1.1 };
    std::array<OctaveCurve, 2> onsetToneDb {}, lateToneDb {};
    double rolloffHz = 7000;
    double ceilingHz = 17000;
    double secondHz = 0;
    double totalDelaySeconds = 3.2;
    double delaySpread = 2.6;
    double scatterMs = 9;
    std::array<std::array<double, kOnsetStages>, 2> onsetMs { { { 3, 7, 50, 85, 115 }, { 3, 7, 45, 90, 120 } } };
    std::array<double, 2> onsetLevel { 0.6, 0.6 };
    std::array<double, 2> leadLevel {};
    double leadMs = 0;
    std::array<std::array<double, 2>, 2> pathMs { { { 0, 18 }, { 18, 0 } } };
    std::array<std::array<double, 2>, 2> pathDb {};
    double levelDb = 0;
    bool normalise = false;
    double motion = 0;
    double motionHz = 0.5;
    double onsetMotion = 1;
    double stray = 1;
    std::uint64_t seed = 1;
    std::array<double, kOnsetStages> roomOnsetMs {};
    double roomTotalSeconds = 0, roomPathMs = 0;
};

class Tank
{
public:
    void plan (double sampleRate, const LateSettings& settings, int side);
    void prepare (double sampleRate, const LateSettings& settings, int side);
    void follow (const Tank& next);
    void reset();
    void process (const float* inL, const float* inR, float* out, int numSamples);
    double totalDelaySeconds() const;
    void setMotion (double depth, double hz);
    void setFrozen (bool on) { frozen = on; }

private:
    static constexpr int kBatch = 32;
    using Grid = std::array<std::array<float, kBatch>, kLines>;
    using Frames = std::array<std::array<float, kLines>, kBatch>;

    struct DelayBank
    {
        std::vector<float> data;
        std::array<int, kLines> delay {};
        std::size_t stride = 0;
        int length = 0, position = 0, room = 0;
        std::array<int, kLines> next {};
        std::array<float, kLines> like {};
        int fadeAt = -1, fadeLength = 1;

        void prepare (double rate);
        bool follow (const std::array<int, kLines>& wanted);
        void reset();
        void exchange (Grid& rows, int n);
        void read (Grid& rows, int n) const;
        void write (const Grid& rows, int n);
        void advance (int n);
    };

    struct FilterBank
    {
        alignas (64) std::array<std::array<float, kLines>, kOctaves> a1, a2, a3, pass, band, low;
        alignas (64) std::array<std::array<float, kLines>, kOctaves> s1, s2;

        void set (int octave, int line, const Biquad& b);
        void follow (const FilterBank& to, float by);
        void process (Frames& frames, int n);
    };

    struct Rotor
    {
        static constexpr int kPairs = kLines / 2;
        static constexpr int kStep = kBatch;

        std::array<std::array<double, kPairs>, 2> phase {}, speed {};
        alignas (64) std::array<float, kPairs> cosine {}, sine {}, cosineStep {}, sineStep {};

        void advance (double depth, double turnsPerStep, double stray);
        void process (float* values);
        void apply (float* values) const;
    };

    struct Chain
    {
        double gain = 1;
        std::vector<Biquad> sections;
        std::vector<std::array<double, 2>> state;

        double process (double x);
    };

    struct TwinChain
    {
        using Pair = std::array<double, 2>;
        struct Section
        {
            alignas (16) Pair b0, b1, b2, a1, a2, s0, s1;
        };

        alignas (16) Pair gain { 1, 1 };
        std::array<Section, kOctaves> sections {};

        void set (int lane, const OctaveDesign& d);
        void follow (const TwinChain& to, double by);
        double process (double x, double y);
    };

    double rate = 48000;
    std::array<DelayBank, kOnsetStages> onset;
    std::array<DelayBank, kScatterStages> scatter;
    DelayBank lines;
    std::array<LiveDelay, 2> path;
    int roomPath = 0;
    FilterBank absorption;
    TwinChain tone;
    Chain rolloff;
    Rotor onsetRotor, loopRotor;
    double motion = 0, motionTarget = 0, motionHz = 0.5, onsetMotion = 1, onsetTarget = 1, stray = 1, strayTarget = 1;
    int countdown = 0, shortest = 1;
    const Tank* target = nullptr;
    int gliding = 0, rest = 0, turnOf = 0;
    bool moving = false;
    void approach();
    bool frozen = false;
    float held = 0;
    float onsetLevel = 0;
    float leadLevel = 0;
    std::array<float, 2048> leadRing {};
    int leadAt = 0, leadDelay = 0;
    alignas (64) std::array<std::array<float, kLines>, kScatterStages> scatterGain {};
    alignas (64) std::array<float, kLines> lineGain {}, inputL {}, inputR {}, output {}, flip {};
};

class LateEngine
{
public:
    void plan (double sampleRate, const LateSettings& settings, bool mono = false);
    void prepare (double sampleRate, const LateSettings& settings, bool mono = false);
    void follow (const LateEngine& next);
    void reset();
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);
    double totalDelaySeconds() const;
    void setMotion (double depth, double hz);
    void setFrozen (bool on);

private:
    std::vector<Tank> tanks;
};
}
