#pragma once

#include "Parameters.h"

#include <vector>

struct Preset
{
    juce::String section, name;
    reverb::Algorithm algorithm = reverb::Algorithm::v1;
    std::array<double, param::kPresetValues> values {};
    bool user = false;
};

juce::String algorithmId (reverb::Algorithm);
juce::String algorithmLabel (reverb::Algorithm);
reverb::Algorithm algorithmFrom (const juce::String& id);

class PresetBank
{
public:
    PresetBank();
    const std::vector<Preset>& all() const { return presets; }
    int find (const juce::String& section, const juce::String& name) const;
    juce::String save (Preset preset);
    juce::String remove (int index);
    static juce::File folder();
    static constexpr const char* kUser = "My presets";

private:
    std::vector<Preset> presets;
    void add (const juce::String& table, bool user);
    bool write() const;
    static juce::File file() { return folder().getChildFile ("Presets.tsv"); }
};
