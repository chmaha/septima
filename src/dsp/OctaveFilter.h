#pragma once

#include <array>

namespace reverb
{
inline constexpr int kOctaves = 10;
inline constexpr std::array<double, kOctaves> kOctaveHz { 31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };

using OctaveCurve = std::array<double, kOctaves>;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

struct OctaveDesign
{
    double gain = 1;
    std::array<Biquad, kOctaves> sections;
    double peakDb = 0;
};

double interpolate (const OctaveCurve& curve, double hz);

OctaveDesign designOctaveFilter (const OctaveCurve& gainDb, double sampleRate, bool relativeError = false);
}
