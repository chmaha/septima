#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <functional>
#include <utility>

inline juce::AudioBuffer<float> levelSignal (bool pink, int n)
{
    juce::Random r (7);
    juce::AudioBuffer<float> b (2, n);
    for (int c = 0; c < 2; ++c)
    {
        double a0 = 0, a1 = 0, a2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 2 * r.nextFloat() - 1;
            a0 = 0.99765 * a0 + w * 0.0990460;
            a1 = 0.96300 * a1 + w * 0.2965164;
            a2 = 0.57000 * a2 + w * 1.0526913;
            b.setSample (c, i, float (pink ? 0.05 * (a0 + a1 + a2 + 0.1848 * w) : 0.1 * w));
        }
    }
    return b;
}

inline double level (const juce::AudioBuffer<float>& b, int from)
{
    double e = 1e-20;
    for (int c = 0; c < 2; ++c)
        for (int i = from; i < b.getNumSamples(); ++i) e += double (b.getSample (c, i)) * b.getSample (c, i);
    return 10 * std::log10 (e / (2.0 * (b.getNumSamples() - from)));
}

inline std::pair<double, double> wetLevels (const std::function<void (juce::AudioBuffer<float>&)>& play)
{
    const auto one = [&] (bool pink) {
        auto b = levelSignal (pink, 4 * 48000);
        const double in = level (b, 120000);
        play (b);
        return level (b, 120000) - in;
    };
    const double white = one (false);
    return { white, one (true) };
}
