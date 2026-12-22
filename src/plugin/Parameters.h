#pragma once

#include "Controls.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace param
{
enum Id { rt, size, pre, diff, dens, mod, roll, hfm, hfx, lfm, lfx, vlf, early, late, eroll, esel, dms, ddb, dmod, mix, out, algo, eqOn, lcOn, lcHz, loOn, loShelf, loDb, loHz, loQ, midOn, midDb, midHz, midQ, hiOn, hiShelf, hiDb, hiHz, hiQ, hcOn, hcHz, duckOn, duckAll, duckKey, duckThr, duckRatio, duckAtk, duckRel, duckTrim, compOn, compThr, compRatio, compAtk, compRel, compGain, surMode, surFeed, surFeedMs, surToCentre, surMonoCentre, surFlip, trim0, trim1, trim2, trim3, trim4, trim5, lag0, lag1, lag2, lag3, lag4, lag5, width0, width1, width2, width3, width4, width5, count };
inline constexpr int kFeedOff = -24, kTrimOff = -24;
juce::StringArray surroundModes();
inline constexpr int kPresetValues = mix;

enum class Shape { linear, log, square };

struct Spec
{
    const char* id;
    const char* name;
    const char* label;
    double lo, hi;
    Shape shape;
    double step, initial;
};

const Spec& spec (int id);
juce::String text (int id, double value);
double parse (int id, const juce::String& text);
double snap (int id, double value);
juce::NormalisableRange<float> range (int id);
juce::AudioProcessorValueTreeState::ParameterLayout layout();
bool usedByNonlinear (int id);
reverb::Controls controls (reverb::Algorithm algorithm, const std::array<double, count>& values);
}
