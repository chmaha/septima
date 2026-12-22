#include <juce_audio_processors/juce_audio_processors.h>

#include <chrono>
#include <cstdio>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}

juce::AudioProcessorParameter* find (juce::AudioPluginInstance& p, const juce::String& name)
{
    for (auto* q : p.getParameters())
        if (q->getName (64) == name) return q;
    return nullptr;
}
}

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, argv[1]);
    check (found.size() == 1, "plugin found");
    if (found.isEmpty()) return 1;

    juce::String error;
    const double rate = 48000;
    const int block = 128;
    auto plugin = format.createInstanceFromDescription (*found[0], rate, block, error);
    check (plugin != nullptr, "plugin loads " + error);
    if (plugin == nullptr) return 1;
    plugin->enableAllBuses();
    plugin->prepareToPlay (rate, block);

    juce::AudioBuffer<float> buffer (std::max (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), block);
    juce::MidiBuffer midi;
    juce::Random random (1);
    double worst = 0, busy = 0;
    long blocks = 0;
    const auto play = [&] (double seconds, bool noise, bool live) {
        float peak = 0, jump = 0, last = 0;
        bool finite = true;
        for (int n = 0; n < int (seconds * rate / block); ++n)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i) buffer.setSample (c, i, noise ? 0.2f * (random.nextFloat() - 0.5f) : 0.0f);
            const auto t = std::chrono::steady_clock::now();
            plugin->processBlock (buffer, midi);
            const double used = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count();
            worst = std::max (worst, used);
            busy += used;
            ++blocks;
            for (int i = 0; i < block; ++i)
            {
                const float v = buffer.getSample (0, i);
                finite = finite && std::isfinite (v);
                peak = std::max (peak, std::abs (v));
                jump = std::max (jump, std::abs (v - last));
                last = v;
            }
            if (live)
            {
                juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
                juce::Thread::sleep (1);
            }
        }
        return std::tuple (peak, jump, finite);
    };

    auto* mix = find (*plugin, "Mix");
    auto* decay = find (*plugin, "Reverb Time");
    check (mix && decay, "parameters present");
    if (! mix || ! decay) return 1;
    int own = 0;
    for (auto* p : plugin->getParameters()) own += p->getName (64) != "Bypass" && ! p->getName (64).startsWith ("MIDI CC");
    check (own == 79, juce::String (own) + " controls");
    mix->setValueNotifyingHost (1);

    auto [peak, jump, finite] = play (2, true, false);
    check (finite && peak > 0.005f && peak < 2, "wet output level " + juce::String (peak, 3));
    play (6, false, true);
    auto [rest, j2, f2] = play (0.5, false, false);
    check (rest < 1e-4f, "tail dies away, " + juce::String (juce::Decibels::gainToDecibels (rest), 1) + " dB");

    play (0.5, true, true);
    bool stable = true;
    float loudest = 0;
    for (int k = 0; k < 60; ++k)
    {
        for (auto* p : plugin->getParameters())
            if (p->getName (64) != "Bypass" && random.nextFloat() < 0.3f) p->setValueNotifyingHost (random.nextFloat());
        auto [a, b, c] = play (0.1, true, true);
        stable = stable && c;
        loudest = std::max (loudest, a);
    }
    check (stable && loudest < 20, "random parameter changes, loudest " + juce::String (loudest, 2));

    play (0.5, true, true);
    decay->setValueNotifyingHost (0.4f);
    play (0.3, true, true);
    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    const auto kept = decay->getCurrentValueAsText();
    decay->setValueNotifyingHost (0.9f);
    play (0.3, true, true);
    plugin->setStateInformation (saved.getData(), int (saved.getSize()));
    play (0.3, true, true);
    check (decay->getCurrentValueAsText() == kept && kept != decay->getText (0.9f, 64), "state is restored, " + kept + " -> " + decay->getCurrentValueAsText());

    for (double r : { 44100.0, 96000.0, 192000.0 })
    {
        plugin->releaseResources();
        plugin->prepareToPlay (r, block);
        auto [a, b, c] = play (0.5, true, false);
        check (c && a < 20, "runs at " + juce::String (r));
    }
    plugin->releaseResources();
    plugin->prepareToPlay (rate, block);
    busy = worst = 0;
    blocks = 0;
    play (5, true, false);
    std::printf ("      cpu %.1f %%, slowest block %.2f ms of %.2f\n", 100 * busy / (blocks * block / rate), worst * 1000, block / rate * 1000);

    {
        using Set = juce::AudioChannelSet;
        juce::StringArray took, refused;
        for (const auto& [in, out, name] : { std::tuple { Set::create5point1(), Set::create5point1(), "5.1" }, std::tuple { Set::stereo(), Set::create5point1(), "stereo to 5.1" }, std::tuple { Set::quadraphonic(), Set::quadraphonic(), "quad" },
                                              std::tuple { Set::create7point1(), Set::create7point1(), "7.1" }, std::tuple { Set::create7point1point4(), Set::create7point1point4(), "7.1.4" }, std::tuple { Set::create9point1point6(), Set::create9point1point6(), "9.1.6" } })
        {
            auto layout = plugin->getBusesLayout();
            layout.inputBuses.getReference (0) = in;
            layout.outputBuses.getReference (0) = out;
            if (layout.inputBuses.size() > 1) layout.inputBuses.getReference (1) = in;
            plugin->releaseResources();
            const bool ok = plugin->setBusesLayout (layout);
            (ok ? took : refused).add (name);
            if (! ok) continue;
            plugin->prepareToPlay (rate, block);
            juce::AudioBuffer<float> b (std::max (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), block);
            std::vector<float> energy (std::size_t (out.size()), 0.0f);
            for (int n = 0; n < 400; ++n)
            {
                b.clear();
                if (n == 0)
                    for (int c = 0; c < in.size(); ++c) b.setSample (c, 0, 1);
                plugin->processBlock (b, midi);
                if (n > 20)
                    for (int c = 0; c < out.size(); ++c) energy[std::size_t (c)] += b.getRMSLevel (c, 0, block);
            }
            int quiet = 0;
            for (float e : energy) quiet += e < 1e-6f;
            check (quiet <= 1, juce::String ("VST3 ") + name + ": " + juce::String (out.size() - quiet) + " of " + juce::String (out.size()) + " outputs carry reverb");
        }
        check (refused.isEmpty(), "VST3 takes every surround layout, with a sidechain as wide as the track" + (refused.isEmpty() ? juce::String() : ", refused " + refused.joinIntoString (", ")));
        auto layout = plugin->getBusesLayout();
        layout.inputBuses.getReference (0) = Set::stereo();
        layout.outputBuses.getReference (0) = Set::stereo();
        if (layout.inputBuses.size() > 1) layout.inputBuses.getReference (1) = Set::stereo();
        plugin->releaseResources();
        plugin->setBusesLayout (layout);
        plugin->prepareToPlay (rate, block);
    }

    if (argc > 2)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        check (editor != nullptr, "editor opens");
        if (editor != nullptr)
        {
            editor->addToDesktop (0);
            editor->setVisible (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (std::atoi (argv[2]));
            plugin->editorBeingDeleted (editor.get());
        }
    }
    plugin.reset();
    std::printf ("%d failures\n", failures);
    return failures;
}
