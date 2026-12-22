#include "Processor.h"
#include "Editor.h"

namespace
{
constexpr float kWetTrim = 0.75f;

float dryLevel (double mix) { return float (mix <= 50 ? 1.0 : std::pow (std::max (0.0, 2 - mix / 50), 1.5)); }
float wetLevel (double mix) { return float (mix >= 50 ? 1.0 : std::pow (std::max (0.0, mix / 50), 1.5)); }
}

SeptimaProcessor::SeptimaProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo()).withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)), Thread ("Septima engine"), state (*this, nullptr, "Septima", param::layout())
{
    for (int i = 0; i < param::count; ++i)
    {
        parameters[std::size_t (i)] = state.getParameter (param::spec (i).id);
        raw[std::size_t (i)] = state.getRawParameterValue (param::spec (i).id);
        state.addParameterListener (param::spec (i).id, this);
    }
    load (juce::jmax (0, presets.find ("Halls", "Large Hall")));
    startThread();
}

SeptimaProcessor::~SeptimaProcessor()
{
    stopThread (4000);
    for (int i = 0; i < param::count; ++i) state.removeParameterListener (param::spec (i).id, this);
}

reverb::Controls SeptimaProcessor::controls() const
{
    std::array<double, param::count> v {};
    for (int i = 0; i < param::count; ++i) v[std::size_t (i)] = value (i);
    return param::controls (algorithm(), v);
}

void SeptimaProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    const juce::ScopedLock lock (engineLock);
    dirty = false;
    ready = false;
    const auto stereo = juce::AudioChannelSet::stereo();
    const auto inSet = getBus (true, 0) != nullptr && getBus (true, 0)->isEnabled() ? getBus (true, 0)->getCurrentLayout() : stereo;
    const auto outSet = getBus (false, 0) != nullptr ? getBus (false, 0)->getCurrentLayout() : stereo;
    lay = surround::makeSurroundLayout (inSet.size() > 0 ? inSet : stereo, outSet.size() >= 2 ? outSet : stereo);
    const int block = juce::jmax (1, blockSize);
    const auto c = controls();
    planes.clear();
    for (int p = 0; p < int (lay.planes.size()); ++p)
    {
        auto plane = std::make_unique<Plane>();
        plane->engine = std::make_unique<reverb::M7Reverb>();
        plane->engine->vary (p);
        plane->engine->prepare (sampleRate, c);
        plane->send.setSize (2, block);
        plane->wet.setSize (2, block);
        plane->delayed.setSize (2, juce::nextPowerOfTwo (int (0.052 * sampleRate) + 4));
        plane->delayed.clear();
        planes.push_back (std::move (plane));
    }
    edges.clear();
    edgeMode = edgeFlags = -1;
    history.setSize (2 * int (lay.planes.size()), juce::nextPowerOfTwo (int (0.102 * sampleRate) + 4));
    history.clear();
    historyAt = 0;
    input.setSize (juce::jmax (1, lay.numIn), block);
    wetSum.setSize (lay.numOut, block);
    glide = 1 - std::exp (-1 / (0.03 * sampleRate));
    feed = value (param::surFeed) <= param::kFeedOff + 0.05 ? 0 : juce::Decibels::decibelsToGain (value (param::surFeed));
    feedLag = value (param::surFeedMs) * 0.001 * sampleRate;
    for (int p = 0; p < int (planes.size()); ++p)
    {
        auto& pl = *planes[std::size_t (p)];
        const int row = surround::planeRow (lay, p, value (param::surFlip) > 0.5);
        const double t = value (param::trim0 + row);
        pl.trim = t <= param::kTrimOff + 0.05 ? 0 : juce::Decibels::decibelsToGain (t);
        pl.width = value (param::width0 + row) * 0.01;
        pl.lag = value (param::lag0 + row) * 0.001 * sampleRate;
    }
    eq.prepare (sampleRate, lay.numOut);
    ducker.prepare (sampleRate);
    compressor.prepare (sampleRate);
    key.assign (std::size_t (juce::jmax (1, blockSize)), 0.0f);
    duck.assign (std::size_t (juce::jmax (1, blockSize)), 1.0f);
    squeeze.assign (std::size_t (juce::jmax (1, blockSize)), 1.0f);
    makeup.reset (sampleRate, 0.03);
    makeup.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (float (value (param::compOn) > 0.5 ? value (param::compGain) : 0.0)));
    dryGain.reset (sampleRate, 0.03);
    wetGain.reset (sampleRate, 0.03);
    const float level = juce::Decibels::decibelsToGain (float (value (param::out)));
    dryGain.setCurrentAndTargetValue (level * dryLevel (value (param::mix)));
    wetGain.setCurrentAndTargetValue (level * wetLevel (value (param::mix)) * kWetTrim);
    ready = true;
}

void SeptimaProcessor::reset()
{
    for (auto& p : planes) p->engine->reset();
    history.clear();
    for (auto& p : planes) p->delayed.clear();
    eq.reset();
    ducker.reset();
    compressor.reset();
}

bool SeptimaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    if (l.inputBuses.size() > 1 && l.getChannelSet (true, 1).size() > 16) return false;
    const auto out = l.getMainOutputChannelSet();
    if (out == juce::AudioChannelSet::stereo()) return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
    if (! surround::surroundOutputSupported (out) && ! surround::channelCountOnly (out)) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo() || in == out || surround::surroundInputFits (in, out);
}

void SeptimaProcessor::crossfeed (int n)
{
    const int np = int (planes.size());
    const int mode = juce::jlimit (0, 7, int (std::lround (value (param::surMode))));
    const bool toCentre = value (param::surToCentre) > 0.5, flip = value (param::surFlip) > 0.5;
    const int flags = (toCentre ? 1 : 0) | (flip ? 2 : 0);
    if (mode != edgeMode || flags != edgeFlags)
    {
        edges = surround::surroundEdges (lay, mode, toCentre, flip);
        edgeMode = mode;
        edgeFlags = flags;
    }
    const double x = value (param::surFeed);
    const double feedTarget = x <= param::kFeedOff + 0.05 || edges.empty() ? 0.0 : juce::Decibels::decibelsToGain (x);
    const int size = history.getNumSamples(), mask = size - 1;
    const double lagTarget = juce::jlimit (0.0, double (size - 4), value (param::surFeedMs) * 0.001 * getSampleRate());
    std::array<float, 64> sum {};
    for (int i = 0; i < n; ++i)
    {
        for (int p = 0; p < np && p < 32; ++p)
        {
            history.setSample (2 * p, historyAt, planes[std::size_t (p)]->send.getSample (0, i));
            history.setSample (2 * p + 1, historyAt, planes[std::size_t (p)]->send.getSample (1, i));
        }
        feed += glide * (feedTarget - feed);
        feedLag += glide * (lagTarget - feedLag);
        if (feed > 1e-5)
        {
            sum.fill (0);
            const double at = historyAt - feedLag;
            const int whole = int (std::floor (at));
            const float frac = float (at - whole);
            const int a = whole & mask, b = (whole + 1) & mask;
            for (const auto& e : edges)
                if (e.dst < 64 && e.src < history.getNumChannels())
                {
                    const float* h = history.getReadPointer (e.src);
                    sum[std::size_t (e.dst)] += float (e.gain) * (h[a] + frac * (h[b] - h[a]));
                }
            for (int p = 0; p < np && p < 32; ++p)
            {
                auto& send = planes[std::size_t (p)]->send;
                if (lay.planes[std::size_t (p)].mono())
                {
                    const float v = send.getSample (0, i) + float (feed) * sum[std::size_t (2 * p)];
                    send.setSample (0, i, v);
                    send.setSample (1, i, v);
                }
                else
                {
                    send.setSample (0, i, send.getSample (0, i) + float (feed) * sum[std::size_t (2 * p)]);
                    send.setSample (1, i, send.getSample (1, i) + float (feed) * sum[std::size_t (2 * p + 1)]);
                }
            }
        }
        historyAt = (historyAt + 1) & mask;
    }
}

void SeptimaProcessor::mixPlanes (int n)
{
    if (! lay.surround)
    {
        wetSum.copyFrom (0, 0, planes.front()->wet, 0, 0, n);
        wetSum.copyFrom (1, 0, planes.front()->wet, 1, 0, n);
        return;
    }
    wetSum.clear (0, n);
    const bool flip = value (param::surFlip) > 0.5;
    const double rate = getSampleRate();
    for (int p = 0; p < int (planes.size()); ++p)
    {
        const auto& P = lay.planes[std::size_t (p)];
        auto& pl = *planes[std::size_t (p)];
        const int row = surround::planeRow (lay, p, flip);
        const double t = value (param::trim0 + row);
        const double trimTarget = t <= param::kTrimOff + 0.05 ? 0.0 : juce::Decibels::decibelsToGain (t);
        const double widthTarget = value (param::width0 + row) * 0.01;
        const int size = pl.delayed.getNumSamples(), mask = size - 1;
        const double lagTarget = juce::jlimit (0.0, double (size - 4), value (param::lag0 + row) * 0.001 * rate);
        const float* l = pl.wet.getReadPointer (0);
        const float* r = pl.wet.getReadPointer (1);
        float* da = pl.delayed.getWritePointer (0);
        float* db = pl.delayed.getWritePointer (1);
        float* oa = wetSum.getWritePointer (P.outA);
        float* ob = P.mono() ? nullptr : wetSum.getWritePointer (P.outB);
        for (int i = 0; i < n; ++i)
        {
            pl.trim += glide * (trimTarget - pl.trim);
            pl.width += glide * (widthTarget - pl.width);
            pl.lag += glide * (lagTarget - pl.lag);
            const double m = 0.5 * (l[i] + r[i]);
            if (ob != nullptr)
            {
                const double sd = 0.5 * (l[i] - r[i]) * pl.width;
                da[pl.at] = float (pl.trim * (m + sd));
                db[pl.at] = float (pl.trim * (m - sd));
            }
            else
                da[pl.at] = float (pl.trim * m);
            const double at = pl.at - pl.lag;
            const int whole = int (std::floor (at));
            const float frac = float (at - whole);
            const int a = whole & mask, b = (whole + 1) & mask;
            oa[i] += da[a] + frac * (da[b] - da[a]);
            if (ob != nullptr) ob[i] += db[a] + frac * (db[b] - db[a]);
            pl.at = (pl.at + 1) & mask;
        }
    }
}

void SeptimaProcessor::refresh()
{
    if (! ready || holding > 0 || ! dirty.exchange (false)) return;
    const auto c = controls();
    const bool again = fresh.exchange (false);
    for (auto& p : planes) p->engine->change (c, again);
}

void SeptimaProcessor::run()
{
    while (! threadShouldExit())
    {
        {
            const juce::ScopedLock lock (engineLock);
            if (ready)
                for (auto& p : planes) p->engine->collect();
            refresh();
        }
        wait (15);
    }
}

void SeptimaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals guard;
    const int total = buffer.getNumSamples();
    if (! ready || total == 0 || buffer.getNumChannels() < 2) return;
    if (isNonRealtime())
    {
        const juce::ScopedLock lock (engineLock);
        for (auto& p : planes) p->engine->collect();
        refresh();
    }
    if ((int) key.size() < total)
    {
        key.resize (std::size_t (total));
        duck.resize (std::size_t (total), 1.0f);
        squeeze.resize (std::size_t (total), 1.0f);
    }
    const auto side = getBusCount (true) > 1 ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();
    const int inCh = juce::jmin (lay.numIn, getMainBusNumInputChannels(), buffer.getNumChannels());
    const int outCh = juce::jmin (lay.numOut, buffer.getNumChannels());
    const bool external = value (param::duckKey) > 0.5 && side.getNumChannels() > 0;
    const float trim = juce::Decibels::decibelsToGain (float (value (param::duckTrim)));
    for (int i = 0; i < total; ++i)
    {
        float k = 0;
        if (external)
            for (int c = 0; c < side.getNumChannels(); ++c) k = juce::jmax (k, std::abs (side.getSample (c, i)));
        else
            for (int c = 0; c < inCh; ++c) k = juce::jmax (k, std::abs (buffer.getSample (c, i)));
        key[std::size_t (i)] = std::isfinite (k) ? juce::jmin (trim * k, 1.0e4f) : 0.0f;
    }
    ducker.process (key.data(), duck.data(), total, { value (param::duckOn) > 0.5, value (param::duckThr), value (param::duckRatio), value (param::duckAtk), value (param::duckRel) });
    duckCut = float (ducker.reductionDb());
    const bool duckAll = value (param::duckAll) > 0.5;
    const reverb::DuckSettings squeezing { value (param::compOn) > 0.5, value (param::compThr), value (param::compRatio), value (param::compAtk), value (param::compRel) };
    makeup.setTargetValue (juce::Decibels::decibelsToGain (float (squeezing.on ? value (param::compGain) : 0.0)));

    const float level = juce::Decibels::decibelsToGain (float (value (param::out)));
    dryGain.setTargetValue (level * dryLevel (value (param::mix)));
    wetGain.setTargetValue (level * wetLevel (value (param::mix)) * kWetTrim);

    const auto settings = eqSettings();
    const bool flip = value (param::surFlip) > 0.5, hard = value (param::surMonoCentre) > 0.5;
    const bool hasCentre = lay.centreOut >= 0;
    const float phantom = lay.surround ? 0.70710678f : 1.0f;
    const int np = int (planes.size());
    for (int done = 0; done < total;)
    {
        const int n = juce::jmin (total - done, input.getNumSamples());
        for (int c = 0; c < input.getNumChannels(); ++c)
            if (c < inCh) input.copyFrom (c, 0, buffer, c, done, n);
            else input.clear (c, 0, n);
        for (int p = 0; p < np; ++p)
        {
            const auto& P = lay.planes[std::size_t (p)];
            auto& send = planes[std::size_t (p)]->send;
            if (lay.surround && lay.monoIn)
            {
                const float g = P.centre ? (hasCentre && hard ? 1.0f : 0.0f) : P.front ? (hasCentre && hard ? 0.0f : phantom) : 0.0f;
                send.copyFrom (0, 0, input.getReadPointer (0), n, g);
                send.copyFrom (1, 0, input.getReadPointer (0), n, g);
                continue;
            }
            const int a = P.inA >= 0 && P.inA < inCh ? P.inA : lay.surround ? -1 : 0;
            const int b = P.mono() ? a : P.inB >= 0 && P.inB < inCh ? P.inB : lay.surround ? -1 : a;
            if (a >= 0) send.copyFrom (0, 0, input, a, 0, n); else send.clear (0, 0, n);
            if (b >= 0) send.copyFrom (1, 0, input, b, 0, n); else send.clear (1, 0, n);
        }
        if (lay.surround) crossfeed (n);
        const float* ducking = duck.data() + done;
        for (auto& pl : planes)
            pl->engine->process (pl->send.getReadPointer (0), pl->send.getReadPointer (1), pl->wet.getWritePointer (0), pl->wet.getWritePointer (1), n, duckAll ? nullptr : ducking);
        mixPlanes (n);
        if (duckAll)
            for (int c = 0; c < outCh; ++c)
                juce::FloatVectorOperations::multiply (wetSum.getWritePointer (c), ducking, n);
        std::fill_n (key.begin(), n, 0.0f);
        for (int c = 0; c < outCh; ++c)
        {
            const float* w = wetSum.getReadPointer (c);
            for (int i = 0; i < n; ++i) key[std::size_t (i)] = juce::jmax (key[std::size_t (i)], std::abs (w[i]));
        }
        compressor.process (key.data(), squeeze.data(), n, squeezing);
        for (int i = 0; i < n; ++i) squeeze[std::size_t (i)] *= makeup.getNextValue();
        for (int c = 0; c < outCh; ++c) juce::FloatVectorOperations::multiply (wetSum.getWritePointer (c), squeeze.data(), n);
        eq.process (wetSum.getArrayOfWritePointers(), outCh, n, settings);
        auto dryGlide = dryGain, wetGlide = wetGain;
        for (int c = 0; c < outCh; ++c)
        {
            auto d = dryGain, w = wetGain;
            float* y = buffer.getWritePointer (c, done);
            const float* x = wetSum.getReadPointer (c);
            const int from = c < int (lay.dryFrom.size()) ? lay.dryFrom[std::size_t (c)] : -1;
            float g = 1;
            int src = from;
            if (lay.surround && lay.monoIn && (c == lay.centreOut || c == lay.leftOut || c == lay.rightOut))
            {
                g = c == lay.centreOut ? (hard ? 1.0f : 0.0f) : (hasCentre && hard ? 0.0f : phantom);
                src = 0;
            }
            else if (! lay.surround) src = juce::jmin (c, inCh - 1);
            const float* dry = src >= 0 && src < inCh ? input.getReadPointer (src) : nullptr;
            if (c == lay.lfeOut)
            {
                for (int i = 0; i < n; ++i) y[i] = dry != nullptr ? dry[i] : 0.0f;
                continue;
            }
            for (int i = 0; i < n; ++i) y[i] = d.getNextValue() * g * (dry != nullptr ? dry[i] : 0.0f) + w.getNextValue() * x[i];
            dryGlide = d;
            wetGlide = w;
        }
        dryGain = dryGlide;
        wetGain = wetGlide;
        done += n;
    }
    for (int c = outCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, total);
    compCut = float (compressor.reductionDb());
}

reverb::EqSettings SeptimaProcessor::eqSettings() const
{
    using reverb::Curve;
    const bool all = value (param::eqOn) > 0.5;
    const auto on = [&] (int id) { return all && value (id) > 0.5; };
    reverb::EqSettings s;
    s[0] = { Curve::lowCut, value (param::lcHz), 0.7071, 0, on (param::lcOn) };
    s[1] = { value (param::loShelf) > 0.5 ? Curve::lowShelf : Curve::bell, value (param::loHz), value (param::loQ), value (param::loDb), on (param::loOn) };
    s[2] = { Curve::bell, value (param::midHz), value (param::midQ), value (param::midDb), on (param::midOn) };
    s[3] = { value (param::hiShelf) > 0.5 ? Curve::highShelf : Curve::bell, value (param::hiHz), value (param::hiQ), value (param::hiDb), on (param::hiOn) };
    s[4] = { Curve::highCut, value (param::hcHz), 0.7071, 0, on (param::hcOn) };
    return s;
}

double SeptimaProcessor::getTailLengthSeconds() const
{
    return algorithm() == reverb::Algorithm::nonlinear ? 1.5 : value (param::rt) * juce::jmax (1.0, value (param::lfm)) + 0.001 * value (param::pre) + 1.2;
}

juce::AudioProcessorEditor* SeptimaProcessor::createEditor() { return new SeptimaEditor (*this); }

// Presets

void SeptimaProcessor::load (int index)
{
    if (index < 0 || index >= int (presets.all().size())) return;
    const auto p = presets.all()[std::size_t (index)];
    ++holding;
    set (param::algo, double (int (p.algorithm)));
    for (int i = 0; i < param::kPresetValues; ++i)
    {
        auto& q = parameter (i);
        q.setValueNotifyingHost (q.convertTo0to1 (float (p.values[std::size_t (i)])));
    }
    {
        const juce::ScopedLock lock (nameLock);
        sectionName = p.section;
        presetName = p.name;
        for (int i = 0; i < param::kPresetValues; ++i) loaded[std::size_t (i)] = value (i);
        loadedAlgorithm = p.algorithm;
    }
    fresh = true;
    dirty = true;
    --holding;
}

juce::String SeptimaProcessor::saveAs (const juce::String& name)
{
    Preset p;
    p.name = name;
    p.algorithm = algorithm();
    for (int i = 0; i < param::kPresetValues; ++i) p.values[std::size_t (i)] = value (i);
    const auto problem = presets.save (p);
    if (problem.isNotEmpty()) return problem;
    const juce::ScopedLock lock (nameLock);
    sectionName = PresetBank::kUser;
    presetName = name.trim();
    loaded = p.values;
    loadedAlgorithm = p.algorithm;
    return {};
}

juce::String SeptimaProcessor::section() const
{
    const juce::ScopedLock lock (nameLock);
    return sectionName;
}

juce::String SeptimaProcessor::preset() const
{
    const juce::ScopedLock lock (nameLock);
    return presetName;
}

bool SeptimaProcessor::edited() const
{
    const juce::ScopedLock lock (nameLock);
    if (algorithm() != loadedAlgorithm) return true;
    for (int i = 0; i < param::kPresetValues; ++i)
        if (std::abs (value (i) - loaded[std::size_t (i)]) > 1e-4 * juce::jmax (1.0, std::abs (loaded[std::size_t (i)]))) return true;
    return false;
}

double SeptimaProcessor::home (int id) const
{
    const juce::ScopedLock lock (nameLock);
    return id < param::kPresetValues ? loaded[std::size_t (id)] : param::spec (id).initial;
}

// State

juce::ValueTree SeptimaProcessor::snapshot()
{
    juce::ValueTree t ("Septima");
    t.setProperty ("format", 1, nullptr);
    t.setProperty ("algorithm", algorithmId (algorithm()), nullptr);
    t.setProperty ("section", section(), nullptr);
    t.setProperty ("preset", preset(), nullptr);
    for (int i = 0; i < param::count; ++i)
        if (i != param::algo) t.setProperty (param::spec (i).id, value (i), nullptr);
    const juce::ScopedLock lock (nameLock);
    t.setProperty ("loadedAlgorithm", algorithmId (loadedAlgorithm), nullptr);
    juce::StringArray from;
    for (const double v : loaded) from.add (juce::String (v, 6));
    t.setProperty ("loaded", from.joinIntoString (" "), nullptr);
    return t;
}

void SeptimaProcessor::restore (const juce::ValueTree& t)
{
    ++holding;
    set (param::algo, double (int (algorithmFrom (t.getProperty ("algorithm").toString()))));
    for (int i = 0; i < param::count; ++i)
    {
        if (i == param::algo) continue;
        auto& q = parameter (i);
        q.setValueNotifyingHost (q.convertTo0to1 (float (double (t.getProperty (param::spec (i).id, param::spec (i).initial)))));
    }
    {
        const juce::ScopedLock lock (nameLock);
        sectionName = t.getProperty ("section").toString();
        presetName = t.getProperty ("preset").toString();
        const auto from = juce::StringArray::fromTokens (t.getProperty ("loaded").toString(), " ", "");
        for (int i = 0; i < param::kPresetValues; ++i) loaded[std::size_t (i)] = i < from.size() ? from[i].getDoubleValue() : value (i);
        loadedAlgorithm = t.hasProperty ("loadedAlgorithm") ? algorithmFrom (t.getProperty ("loadedAlgorithm").toString()) : algorithm();
    }
    fresh = true;
    dirty = true;
    --holding;
}

void SeptimaProcessor::set (int id, double v)
{
    auto& q = parameter (id);
    q.setValueNotifyingHost (q.convertTo0to1 (float (v)));
}

void SeptimaProcessor::choose (reverb::Algorithm a)
{
    if (a == algorithm()) return;
    auto& q = parameter (param::algo);
    q.beginChangeGesture();
    set (param::algo, double (int (a)));
    q.endChangeGesture();
}

void SeptimaProcessor::swapSlots()
{
    const auto now = snapshot();
    if (otherSlot.isValid()) restore (otherSlot);
    otherSlot = now;
    slotB = ! slotB;
}

void SeptimaProcessor::getStateInformation (juce::MemoryBlock& block)
{
    if (const auto xml = snapshot().createXml()) copyXmlToBinary (*xml, block);
}

void SeptimaProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName ("Septima")) restore (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SeptimaProcessor(); }
