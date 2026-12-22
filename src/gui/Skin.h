#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

struct Scheme
{
    const char* name;
    bool dark;
    juce::uint32 bg, card, ink, dim, track, hot, alt, pill, panel, sheet, k1, k2, edge, shade, onHot;
};

class Skin
{
public:
    static constexpr int kMidnight = 5;

    Skin();
    static const std::vector<Scheme>& schemes();
    const Scheme& get() const { return schemes()[std::size_t (index)]; }
    int chosen() const { return index; }
    void choose (int);
    static juce::Font font (float size, int weight = 400);

private:
    int index = kMidnight;
    static juce::PropertiesFile::Options options();
};
