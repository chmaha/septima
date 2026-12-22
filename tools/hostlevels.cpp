#include "TestSignal.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdio>

int main (int argc, char** argv)
{
    if (argc < 4) return 1;
    const int part = std::atoi (argv[2]), parts = std::atoi (argv[3]);
    juce::ScopedJuceInitialiser_GUI gui;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, argv[1]);
    juce::String error;
    auto p = found.isEmpty() ? nullptr : format.createInstanceFromDescription (*found[0], 48000, 256, error);
    if (p == nullptr) return 1;
    juce::AudioProcessorParameter *program = nullptr, *mix = nullptr;
    for (auto* q : p->getParameters())
    {
        if (q->getName (64) == "Program") program = q;
        if (q->getName (64) == "Mix") mix = q;
    }
    if (program == nullptr || mix == nullptr) return 1;
    const auto settle = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    p->setNonRealtime (true);
    p->prepareToPlay (48000, 256);
    juce::MidiBuffer midi;
    const auto play = [&] (juce::AudioBuffer<float>& b) {
        juce::AudioBuffer<float> x (std::max (2, std::max (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels())), 256);
        for (int at = 0; at + 256 <= b.getNumSamples(); at += 256)
        {
            x.clear();
            for (int c = 0; c < 2; ++c) x.copyFrom (c, 0, b, c, at, 256);
            p->processBlock (x, midi);
            for (int c = 0; c < 2; ++c) b.copyFrom (c, at, x, c, 0, 256);
        }
    };
    const int n = program->getNumSteps();
    for (int i = part; i < n; i += parts)
    {
        const float v = float (i) / float (n - 1);
        program->setValueNotifyingHost (v);
        juce::AudioBuffer<float> kick (2, 512);
        kick.clear();
        play (kick);
        settle (150);
        mix->setValueNotifyingHost (1);
        auto run = levelSignal (false, 48000);
        play (run);
        settle (50);
        const auto [white, pink] = wetLevels (play);
        std::printf ("%s\t%.2f\t%.2f\n", program->getText (v, 128).toRawUTF8(), white, pink);
        std::fflush (stdout);
    }
    return 0;
}
