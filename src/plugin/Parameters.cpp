#include "Parameters.h"

namespace param
{
const Spec& spec (int id)
{
    using enum Shape;
    static const std::array<Spec, count> specs { {
        { "reverbTime", "Reverb Time", "Reverb time", 0.1, 30, log, 0.05, 2.2 },
        { "size", "Size", "Size", 0, 30, linear, 1, 28 },
        { "preDelay", "Pre Delay", "Pre delay", 0, 500, square, 2, 10 },
        { "diffusion", "Diffusion", "Diffusion", 0, 10, linear, 1, 7 },
        { "density", "Density", "Density", 0, 10, linear, 1, 2 },
        { "modulation", "Modulation", "Modulation", -1, 10, linear, 1, 4 },
        { "rolloff", "Rolloff", "Rolloff", 80, 28000, log, -1, 5200 },
        { "highTime", "HF RT Multiply", "HF RT mult", 0.2, 1, linear, 0.05, 0.75 },
        { "highCrossover", "HF Crossover", "HF xover", 200, 16000, log, -1, 3200 },
        { "lowTime", "LF RT Multiply", "LF RT mult", 0.2, 4, log, 0.05, 1.2 },
        { "lowCrossover", "LF Crossover", "LF xover", 80, 4800, log, -1, 800 },
        { "subCut", "VLF Cut", "VLF cut", -21, 0, linear, 1, -12 },
        { "earlyMix", "Early Mix", "Early", 0, 20, linear, 1, 7 },
        { "reverbMix", "Reverb Mix", "Reverb", 0, 20, linear, 1, 20 },
        { "earlyRolloff", "Early Rolloff", "Rolloff", 80, 20000, log, -1, 10800 },
        { "earlySelect", "Early Select", "Select", 0, 31, linear, 1, 13 },
        { "echoTime", "Delay Time", "Time", 100, 1000, log, 4, 252 },
        { "echoLevel", "Delay Level", "Level", -21, -6, linear, 1, -21 },
        { "echoMovement", "Delay Modulation", "Modulation", 0, 10, linear, 1, 0 },
        { "mix", "Mix", "Mix", 0, 100, linear, 1, 35 },
        { "output", "Output", "Output", -24, 12, linear, 0.5, 0 },
        { "algorithm", "Algorithm", "Algorithm", 0, 2, linear, 1, 0 },
        { "eqOn", "EQ", "EQ", 0, 1, linear, 1, 0 },
        { "eqLowCutOn", "EQ Lo Cut On", "Lo cut", 0, 1, linear, 1, 0 },
        { "eqLowCut", "EQ Lo Cut Freq", "Freq", 20, 20000, log, 0, 80 },
        { "eqLowOn", "EQ Low On", "Low", 0, 1, linear, 1, 0 },
        { "eqLowShape", "EQ Low Shape", "Shape", 0, 1, linear, 1, 1 },
        { "eqLowGain", "EQ Low Gain", "Gain", -18, 18, linear, 0.5, 0 },
        { "eqLowFreq", "EQ Low Freq", "Freq", 20, 20000, log, 0, 250 },
        { "eqLowQ", "EQ Low Q", "Q", 0.1, 10, log, 0, 0.7 },
        { "eqMidOn", "EQ Mid On", "Mid", 0, 1, linear, 1, 0 },
        { "eqMidGain", "EQ Mid Gain", "Gain", -18, 18, linear, 0.5, 0 },
        { "eqMidFreq", "EQ Mid Freq", "Freq", 20, 20000, log, 0, 2500 },
        { "eqMidQ", "EQ Mid Q", "Q", 0.1, 10, log, 0, 0.7 },
        { "eqHighOn", "EQ High On", "High", 0, 1, linear, 1, 0 },
        { "eqHighShape", "EQ High Shape", "Shape", 0, 1, linear, 1, 1 },
        { "eqHighGain", "EQ High Gain", "Gain", -18, 18, linear, 0.5, 0 },
        { "eqHighFreq", "EQ High Freq", "Freq", 20, 20000, log, 0, 7000 },
        { "eqHighQ", "EQ High Q", "Q", 0.1, 10, log, 0, 0.7 },
        { "eqHighCutOn", "EQ Hi Cut On", "Hi cut", 0, 1, linear, 1, 0 },
        { "eqHighCut", "EQ Hi Cut Freq", "Freq", 20, 20000, log, 0, 12000 },
        { "duckOn", "Ducker", "Ducker", 0, 1, linear, 1, 0 },
        { "duckAll", "Ducker Mode", "Mode", 0, 1, linear, 1, 0 },
        { "duckKey", "Ducker Key", "Key", 0, 1, linear, 1, 0 },
        { "duckThreshold", "Ducker Threshold", "Threshold", -60, 0, linear, 0.5, -30 },
        { "duckRatio", "Ducker Ratio", "Ratio", 1, 20, log, 0, 4 },
        { "duckAttack", "Ducker Attack", "Attack", 0.1, 100, log, 0, 10 },
        { "duckRelease", "Ducker Release", "Release", 10, 2000, log, 0, 300 },
        { "duckTrim", "Ducker Key Trim", "Trim", -24, 24, linear, 0.5, 0 },
        { "compOn", "Compressor", "Compressor", 0, 1, linear, 1, 0 },
        { "compThreshold", "Compressor Threshold", "Threshold", -60, 0, linear, 0.5, -24 },
        { "compRatio", "Compressor Ratio", "Ratio", 1, 20, log, 0, 2.5 },
        { "compAttack", "Compressor Attack", "Attack", 0.1, 100, log, 0, 15 },
        { "compRelease", "Compressor Release", "Release", 10, 2000, log, 0, 200 },
        { "compMakeup", "Compressor Makeup", "Makeup", -12, 24, linear, 0.5, 0 },
        { "surMode", "Surround Propagation", "Propagation", 0, 7, linear, 1, 0 },
        { "surCrossfeed", "Surround Crossfeed", "Crossfeed", -24, 3, linear, 0.5, -3 },
        { "surCrossfeedDelay", "Surround Crossfeed Delay", "Delay", 0, 100, square, 1, 10 },
        { "surToCentre", "Surround Crossfeed To Centre", "To centre", 0, 1, linear, 1, 1 },
        { "surMonoCentre", "Surround Mono To Centre", "Mono to centre", 0, 1, linear, 1, 0 },
        { "surFlip", "Surround Flip Side / Rear", "Flip side / rear", 0, 1, linear, 1, 0 },
        { "surFrontTrim", "Front Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surCentreTrim", "Centre Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surWideTrim", "Wide Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surSideTrim", "Side Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surRearTrim", "Rear Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surHeightTrim", "Height Wet Trim", "Trim", -24, 12, linear, 0.5, 0 },
        { "surFrontDelay", "Front Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surCentreDelay", "Centre Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surWideDelay", "Wide Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surSideDelay", "Side Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surRearDelay", "Rear Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surHeightDelay", "Height Wet Delay", "Delay", 0, 50, square, 0.5, 0 },
        { "surFrontWidth", "Front Wet Width", "Width", 0, 200, linear, 1, 100 },
        { "surCentreWidth", "Centre Wet Width", "Width", 0, 200, linear, 1, 100 },
        { "surWideWidth", "Wide Wet Width", "Width", 0, 200, linear, 1, 100 },
        { "surSideWidth", "Side Wet Width", "Width", 0, 200, linear, 1, 100 },
        { "surRearWidth", "Rear Wet Width", "Width", 0, 200, linear, 1, 100 },
        { "surHeightWidth", "Height Wet Width", "Width", 0, 200, linear, 1, 100 },
    } };
    return specs[std::size_t (id)];
}

juce::String text (int id, double v)
{
    const auto whole = [&] { return juce::String (juce::roundToInt (v)); };
    switch (id)
    {
        case rt: return juce::String (v, v < 9.995 ? 2 : 1) + " s";
        case size: return v <= 0 ? "Small" : v >= 30 ? "Large" : whole();
        case pre:
        case dms: return whole() + " ms";
        case mod: return v < -0.5 ? "Off" : v < 0.5 ? "Low" : v > 9.5 ? "High" : whole();
        case diff:
        case dens:
        case dmod: return v < 0.5 ? "Low" : v > 9.5 ? "High" : whole();
        case roll:
        case eroll:
        case hfx:
        case lfx:
        case lcHz:
        case loHz:
        case midHz:
        case hiHz:
        case hcHz: return v < 999.5 ? whole() + " Hz" : juce::String (v / 1000, v < 9950 ? 1 : 0) + " kHz";
        case hfm:
        case lfm: return juce::String::fromUTF8 ("\xc3\x97 ") + juce::String (v, 2);
        case vlf:
        case ddb: return v < -20.5 ? "Off" : whole() + " dB";
        case algo: return v < 0.5 ? "V1" : v < 1.5 ? "V2" : "NonLin";
        case eqOn:
        case lcOn:
        case loOn:
        case midOn:
        case hiOn:
        case hcOn:
        case duckOn:
        case compOn: return v < 0.5 ? "Off" : "On";
        case duckAll: return v < 0.5 ? "Tail only" : "All";
        case duckKey: return v < 0.5 ? "Input" : "Sidechain";
        case duckThr:
        case compThr:
        case duckTrim:
        case compGain: return (v > 0.01 ? "+" : "") + juce::String (std::abs (v) < 0.01 ? 0.0 : v, 1) + " dB";
        case duckRatio:
        case compRatio: return juce::String (v, v < 9.95 ? 1 : 0) + " : 1";
        case duckAtk:
        case compAtk:
        case duckRel:
        case compRel: return juce::String (v, v < 1 ? 2 : v < 10 ? 1 : 0) + " ms";
        case loShelf:
        case hiShelf: return v < 0.5 ? "Bell" : "Shelf";
        case loDb:
        case midDb:
        case hiDb: return (v > 0.01 ? "+" : "") + juce::String (std::abs (v) < 0.01 ? 0.0 : v, 1) + " dB";
        case loQ:
        case midQ:
        case hiQ: return juce::String (v, 2);
        case surMode: return surroundModes()[juce::jlimit (0, 7, int (std::lround (v)))];
        case surFeed: return v <= kFeedOff + 0.05 ? "Off" : juce::String (v, 1) + " dB";
        case trim0:
        case trim1:
        case trim2:
        case trim3:
        case trim4:
        case trim5: return v <= kTrimOff + 0.05 ? "Off" : (v > 0.01 ? "+" : "") + juce::String (std::abs (v) < 0.01 ? 0.0 : v, 1) + " dB";
        case surFeedMs: return whole() + " ms";
        case lag0:
        case lag1:
        case lag2:
        case lag3:
        case lag4:
        case lag5: return juce::String (v, v < 9.95 && std::abs (v - std::round (v)) > 0.01 ? 1 : 0) + " ms";
        case width0:
        case width1:
        case width2:
        case width3:
        case width4:
        case width5: return whole() + " %";
        case surToCentre:
        case surMonoCentre:
        case surFlip: return v < 0.5 ? "Off" : "On";
        case mix: return whole() + " %";
        case out: return (v > 0.01 ? "+" : "") + juce::String (std::abs (v) < 0.01 ? 0.0 : v, 1) + " dB";
        default: return whole();
    }
}

juce::StringArray surroundModes()
{
    return { "Full Surround", "True-Stereo Planes", "True-Stereo Planes + LCR", "All Except L/R", "Clustered Natural", "Clustered Strong", "Clustered Localise", "Propagation Off" };
}

double parse (int id, const juce::String& typed)
{
    const auto t = typed.trim().toLowerCase();
    const auto& s = spec (id);
    if (id == algo) return t.contains ("non") ? 2 : t.contains ("2") ? 1 : 0;
    if (id == surMode)
    {
        const auto names = surroundModes();
        for (int i = 0; i < names.size(); ++i)
            if (names[i].toLowerCase() == t) return i;
    }
    if (s.lo == 0 && s.hi == 1 && s.step == 1) return t == "on" || t == "shelf" || t == "all" || t.startsWith ("side") || t == "1" ? 1 : 0;
    if (t == "off") return s.lo;
    if (t == "low" || t == "small") return 0;
    if (t == "high") return 10;
    if (t == "large") return 30;
    double v = t.retainCharacters ("0123456789.-").getDoubleValue();
    if ((id == roll || id == eroll || id == hfx || id == lfx || id == lcHz || id == loHz || id == midHz || id == hiHz || id == hcHz) && t.containsChar ('k')) v *= 1000;
    if (id == rt && t.contains ("ms")) v /= 1000;
    if ((id == pre || id == dms) && t.endsWith ("s") && ! t.contains ("ms")) v *= 1000;
    return juce::jlimit (s.lo, s.hi, v);
}

double snap (int id, double v)
{
    const auto& s = spec (id);
    double step = s.step;
    if (step < 0) step = v < 400 ? 40 : v < 800 ? 80 : v < 2000 ? 200 : 400;
    const double base = s.step < 0 ? 0 : s.lo;
    const double x = step > 0 ? base + step * std::round ((v - base) / step) : v;
    return juce::jlimit (s.lo, s.hi, x);
}

juce::NormalisableRange<float> range (int id)
{
    const auto s = spec (id);
    const auto from = [s] (float, float, float n) {
        const double x = juce::jlimit (0.0, 1.0, double (n));
        return float (s.shape == Shape::log ? s.lo * std::pow (s.hi / s.lo, x) : s.lo + (s.hi - s.lo) * (s.shape == Shape::square ? x * x : x));
    };
    const auto to = [s] (float, float, float v) {
        const double x = juce::jlimit (s.lo, s.hi, double (v));
        const double n = (x - s.lo) / (s.hi - s.lo);
        return float (s.shape == Shape::log ? std::log (x / s.lo) / std::log (s.hi / s.lo) : s.shape == Shape::square ? std::sqrt (n) : n);
    };
    const auto grid = [id] (float, float, float v) { return float (snap (id, v)); };
    return { float (s.lo), float (s.hi), from, to, grid };
}

juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    for (int i = 0; i < count; ++i)
        all.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { spec (i).id, 1 }, spec (i).name, range (i), float (spec (i).initial),
                                                              juce::AudioParameterFloatAttributes().withStringFromValueFunction ([i] (float v, int) { return text (i, v); }).withValueFromStringFunction ([i] (const juce::String& t) { return float (parse (i, t)); })));
    return all;
}

bool usedByNonlinear (int id)
{
    return id >= mix || id == size || id == roll || id == early || id == late || id == esel || id == eroll || id == mix || id == out;
}

reverb::Controls controls (reverb::Algorithm algorithm, const std::array<double, count>& v)
{
    reverb::Controls c;
    c.algorithm = algorithm;
    c.reverbTime = v[rt];
    c.size = v[size];
    c.preDelayMs = v[pre];
    c.diffusion = v[diff];
    c.density = v[dens];
    c.modulation = v[mod];
    c.rolloffHz = v[roll];
    c.hfMultiply = v[hfm];
    c.hfCrossoverHz = v[hfx];
    c.lfMultiply = v[lfm];
    c.lfCrossoverHz = v[lfx];
    c.vlfCutDb = v[vlf];
    c.earlyMix = v[early];
    c.reverbMix = v[late];
    c.earlyRolloffHz = v[eroll];
    c.earlySelect = int (std::lround (v[esel]));
    c.delayMs = v[dms];
    c.delayDb = v[ddb];
    c.delayModulation = v[dmod];
    if (algorithm == reverb::Algorithm::nonlinear)
    {
        c.reverbTime = 1;
        c.preDelayMs = 0;
        c.diffusion = c.density = 5;
        c.modulation = -1;
        c.hfMultiply = c.lfMultiply = 1;
        c.hfCrossoverHz = 4000;
        c.lfCrossoverHz = 400;
        c.vlfCutDb = c.delayDb = -21;
    }
    return c;
}
}
