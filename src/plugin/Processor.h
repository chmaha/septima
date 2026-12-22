#pragma once

#include "M7Reverb.h"
#include "MasterEq.h"
#include "Ducker.h"
#include "Presets.h"
#include "Surround.h"

#include <memory>
#include <vector>

class SeptimaProcessor final : public juce::AudioProcessor, private juce::Thread, private juce::AudioProcessorValueTreeState::Listener
{
public:
    SeptimaProcessor();
    ~SeptimaProcessor() override;

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Septima"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::RangedAudioParameter& parameter (int id) const { return *parameters[std::size_t (id)]; }
    double value (int id) const { return raw[std::size_t (id)]->load(); }
    reverb::Algorithm algorithm() const { return reverb::Algorithm (juce::jlimit (0, 2, int (std::lround (value (param::algo))))); }
    void choose (reverb::Algorithm);
    reverb::Controls controls() const;
    PresetBank& bank() { return presets; }
    void load (int index);
    juce::String saveAs (const juce::String& name);
    juce::String section() const;
    juce::String preset() const;
    bool edited() const;
    double home (int id) const;
    void swapSlots();
    bool onB() const { return slotB; }
    enum Tab { reverbTab, dynamicsTab, surroundTab, eqTab };
    int tab = reverbTab, surroundRow = 0;
    std::atomic<float> duckCut { 0 }, compCut { 0 };
    const surround::SurroundLayout& speakers() const { return lay; }

private:
    void run() override;
    void parameterChanged (const juce::String&, float) override { dirty = true; }
    void refresh();
    juce::ValueTree snapshot();
    void restore (const juce::ValueTree&);
    void set (int id, double value);

    juce::AudioProcessorValueTreeState state;
    std::array<juce::RangedAudioParameter*, param::count> parameters {};
    std::array<std::atomic<float>*, param::count> raw {};
    std::atomic<int> holding { 0 };
    std::atomic<bool> dirty { true }, fresh { false }, ready { false };
    juce::CriticalSection engineLock, nameLock;
    struct Plane
    {
        std::unique_ptr<reverb::M7Reverb> engine;
        juce::AudioBuffer<float> send, wet, delayed;
        double trim = 1, width = 1, lag = 0;
        int at = 0;
    };
    std::vector<std::unique_ptr<Plane>> planes;
    surround::SurroundLayout lay;
    std::vector<surround::SurroundEdge> edges;
    int edgeMode = -1, edgeFlags = -1;
    juce::AudioBuffer<float> history, input, wetSum;
    int historyAt = 0;
    double feed = 0, feedLag = 0, glide = 0.001;
    void mixPlanes (int n);
    void crossfeed (int n);
    PresetBank presets;
    juce::String sectionName, presetName;
    std::array<double, param::kPresetValues> loaded {};
    reverb::Algorithm loadedAlgorithm = reverb::Algorithm::v1;
    juce::ValueTree otherSlot;
    bool slotB = false;
    juce::SmoothedValue<float> dryGain, wetGain;
    reverb::MasterEq eq;
    reverb::Ducker ducker, compressor;
    std::vector<float> key, duck, squeeze;
    juce::SmoothedValue<float> makeup;
    reverb::EqSettings eqSettings() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeptimaProcessor)
};
