#pragma once

#include "OctaveFilter.h"

#include <array>
#include <vector>

namespace reverb
{
enum class Curve { lowCut, lowShelf, bell, highShelf, highCut };

struct EqBand
{
    Curve curve = Curve::bell;
    double hz = 1000, q = 0.7071, db = 0;
    bool on = false;

    bool operator== (const EqBand&) const = default;
};

inline constexpr int kEqBands = 5;
using EqSettings = std::array<EqBand, kEqBands>;

Biquad matchedBiquad (const EqBand& band, double sampleRate);
double analogPower (const EqBand& band, double hz);
double biquadPower (const Biquad& c, double hz, double sampleRate);
double responseDb (const EqSettings& settings, double hz, double sampleRate);

class MasterEq
{
public:
    void prepare (double sampleRate, int channels);
    void reset();
    void process (float* const* data, int channels, int numSamples, const EqSettings& settings);

private:
    static constexpr int kStep = 16;

    struct Band
    {
        EqBand target;
        double hz = 1000, q = 0.7071, db = 0, amount = 0;
        Biquad now;
        bool running = false;
        std::vector<std::array<double, 2>> state;
    };

    double rate = 48000, glide = 1;
    std::array<Band, kEqBands> bands;
};
}
