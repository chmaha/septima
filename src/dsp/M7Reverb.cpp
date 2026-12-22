#include "M7Reverb.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reverb
{
namespace
{
constexpr double kSwapSeconds = 0.03;

float mixGain (double mix)
{
    return float (std::pow (10.0, (mix - 20) / 20));
}

bool sameSound (Controls a, const Controls& b)
{
    a.earlyMix = b.earlyMix;
    a.reverbMix = b.reverbMix;
    return a.algorithm == b.algorithm && a.reverbTime == b.reverbTime && a.size == b.size && a.preDelayMs == b.preDelayMs && a.diffusion == b.diffusion && a.density == b.density && a.modulation == b.modulation
           && a.rolloffHz == b.rolloffHz && a.hfMultiply == b.hfMultiply && a.hfCrossoverHz == b.hfCrossoverHz && a.lfMultiply == b.lfMultiply && a.lfCrossoverHz == b.lfCrossoverHz && a.vlfCutDb == b.vlfCutDb
           && a.earlyRolloffHz == b.earlyRolloffHz && a.earlySelect == b.earlySelect && a.delayMs == b.delayMs && a.delayDb == b.delayDb && a.delayModulation == b.delayModulation;
}
}

// One fixed setting

void Core::plan (double rate, const Controls& wanted, const Laws& laws)
{
    auto c = wanted;
    c.earlyMix = c.reverbMix = 20;
    settings = engineSettings (c, laws);
    const auto& s = settings;
    gated = c.algorithm == Algorithm::nonlinear;
    early.plan (rate, s.early);
    if (gated) gate.plan (rate, s.gate);
    else late.plan (rate, s.late);
    echo.plan (rate, s.echo);
    for (auto& d : preDelay) d.samples = int (std::max (1.0, std::round (s.lateDelayMs * 0.001 * rate)));
    ring = 0.3 + 0.001 * (s.lateDelayMs + (s.echo.on() ? s.echo.ms : 0)) + (gated ? 1.2 : 1.7 * *std::max_element (s.late.decaySeconds.begin(), s.late.decaySeconds.end()));
}

void Core::prepare (double rate, const Controls& wanted, const Laws& laws)
{
    plan (rate, wanted, laws);
    auto& s = settings;
    for (int corner = 0; corner < 16; ++corner)
    {
        auto c = wanted;
        c.reverbTime = corner & 1 ? 6 : 0.3;
        c.size = corner & 2 ? 30 : 0;
        c.density = corner & 4 ? 10 : 0;
        c.diffusion = corner & 8 ? 10 : 0;
        const auto most = engineSettings (c, laws).late;
        for (std::size_t k = 0; k < kOnsetStages; ++k) s.late.roomOnsetMs[k] = std::max ({ s.late.roomOnsetMs[k], most.onsetMs[0][k], most.onsetMs[1][k] });
        s.late.roomPathMs = std::max ({ s.late.roomPathMs, most.pathMs[0][1], most.pathMs[1][0] });
    }
    s.late.roomTotalSeconds = 4.2;
    early.prepare (rate, s.early);
    if (gated) gate.prepare (rate, s.gate);
    else late.prepare (rate, s.late);
    echo.prepare (rate, s.echo);
    for (auto& d : preDelay) d.prepare (int (0.55 * rate), rate);
    reset();
}

void Core::follow (Core& to)
{
    early.follow (to.early);
    if (gated) gate.follow (to.gate);
    else late.follow (to.late);
    echo.follow (to.echo);
    for (std::size_t i = 0; i < 2; ++i) preDelay[i].follow (to.preDelay[i].samples);
    ring = std::max (ring, to.ring);
}

void Core::reset()
{
    early.reset();
    gate.reset();
    late.reset();
    echo.reset();
    for (auto& d : preDelay) d.reset();
}

void Core::process (const float* inL, const float* inR, float* earlyL, float* earlyR, float* lateL, float* lateR, int numSamples)
{
    std::array<float, kMaxBlock> l, r, feedL, feedR;
    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (kMaxBlock, numSamples - done);
        early.process (inL + done, inR + done, earlyL + done, earlyR + done, n);
        for (int k = 0; k < n; ++k)
        {
            l[std::size_t (k)] = preDelay[0].process (inL[done + k]);
            r[std::size_t (k)] = preDelay[1].process (inR[done + k]);
        }
        std::copy_n (l.begin(), n, feedL.begin());
        std::copy_n (r.begin(), n, feedR.begin());
        echo.add (l.data(), r.data(), feedL.data(), feedR.data(), n);
        if (gated) gate.process (feedL.data(), feedR.data(), lateL + done, lateR + done, n);
        else late.process (feedL.data(), feedR.data(), lateL + done, lateR + done, n);
        if (gated)
            for (int k = done; k < done + n; ++k)
            {
                earlyL[k] += lateL[k];
                earlyR[k] += lateR[k];
            }
        done += n;
    }
}

// A new preset lets the old sound ring out under it; a turned knob moves the running sound

M7Reverb::~M7Reverb()
{
    for (auto* s : playing) delete s;
    delete incoming.load();
    delete turned.load();
    delete held;
    for (auto& s : spent) delete s.load();
    for (auto& s : finished) delete s.load();
}

void M7Reverb::setMix (const Controls& c)
{
    earlyWanted = mixGain (c.earlyMix);
    lateWanted = mixGain (c.reverbMix);
}

void M7Reverb::prepare (double sampleRate, const Controls& c)
{
    rate = sampleRate;
    delete incoming.exchange (nullptr);
    delete turned.exchange (nullptr);
    delete std::exchange (held, nullptr);
    for (auto*& s : playing)
    {
        delete s;
        s = nullptr;
    }
    collect();
    auto* first = new Slot;
    first->core.prepare (rate, c, laws);
    first->input = 1;
    first->generation = ++generation;
    playing[0] = first;
    built = c;
    setMix (c);
    earlyGain = earlyGlide = earlyWanted;
    lateGain = lateGlide = lateWanted;
}

void M7Reverb::vary (int variant)
{
    laws = factoryLaws();
    if (variant == 0) return;
    for (const char* name : { "v1_seed", "v2_seed" })
        if (double* d = laws.find (name)) *d += 7919.0 * variant;
    for (int group = 1; group <= kClusters; ++group)
        for (int path = 0; path < 4; ++path)
            if (double* d = laws.find ("er_seed" + std::to_string (group) + std::to_string (path))) *d += 104729.0 * variant;
}

void M7Reverb::change (const Controls& c, bool fresh)
{
    setMix (c);
    if (sameSound (built, c)) return;
    if (! fresh && c.algorithm == built.algorithm)
    {
        auto* t = new Change { std::make_unique<Core>(), generation };
        t->core->plan (rate, c, laws);
        built = c;
        delete turned.exchange (t);
        return;
    }
    auto* s = new Slot;
    s->core.prepare (rate, c, laws);
    s->inputStep = float (1 / (kSwapSeconds * rate));
    s->generation = ++generation;
    built = c;
    delete incoming.exchange (s);
}

void M7Reverb::collect()
{
    for (auto& s : finished) delete s.exchange (nullptr);
    for (auto& s : spent) delete s.exchange (nullptr);
}

void M7Reverb::turn()
{
    std::atomic<Change*>* place = nullptr;
    for (auto& s : spent)
        if (s.load() == nullptr) place = &s;
    if (place == nullptr) return;
    if (held == nullptr) held = turned.exchange (nullptr);
    if (held == nullptr) return;
    auto& now = *playing[0];
    if (held->generation > now.generation || (held->generation == now.generation && now.core.fading())) return;
    if (held->generation == now.generation)
    {
        now.core.follow (*held->core);
        std::swap (now.target, held->core);
    }
    place->store (std::exchange (held, nullptr));
}

void M7Reverb::reset()
{
    for (auto* s : playing)
        if (s != nullptr) s->core.reset();
}

void M7Reverb::retire (Slot* slot)
{
    for (auto& f : finished)
    {
        Slot* none = nullptr;
        if (f.compare_exchange_strong (none, slot)) return;
    }
}

void M7Reverb::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const float* lateScale)
{
    const auto free = [&] {
        for (const auto& f : finished)
            if (f.load() == nullptr) return true;
        return false;
    };
    if (playing[kSlots - 1] == nullptr && free())
        if (auto* s = incoming.exchange (nullptr))
        {
            for (int k = kSlots - 1; k > 0; --k) playing[std::size_t (k)] = playing[std::size_t (k - 1)];
            playing[0] = s;
            if (auto* old = playing[1])
            {
                old->inputStep = -s->inputStep;
                old->left = (long long) (old->core.ringSeconds() * rate);
            }
        }
    turn();
    if (auto* oldest = playing[kSlots - 1]; oldest != nullptr && oldest->outputStep == 0) oldest->outputStep = float (-1 / (kSwapSeconds * rate));

    std::array<float, Core::kMaxBlock> l, r, el, er, ll, lr, sumEL, sumER, sumLL, sumLR;
    const float glide = float (1 - std::exp (-1 / (0.01 * rate)));
    for (int done = 0; done < numSamples;)
    {
        const int n = std::min (Core::kMaxBlock, numSamples - done);
        for (auto* b : { &sumEL, &sumER, &sumLL, &sumLR }) b->fill (0);
        for (auto* s : playing)
        {
            if (s == nullptr) continue;
            for (int k = 0; k < n; ++k)
            {
                s->input = std::clamp (s->input + s->inputStep, 0.0f, 1.0f);
                l[std::size_t (k)] = s->input * inL[done + k];
                r[std::size_t (k)] = s->input * inR[done + k];
            }
            s->core.process (l.data(), r.data(), el.data(), er.data(), ll.data(), lr.data(), n);
            for (std::size_t k = 0; k < std::size_t (n); ++k)
            {
                s->output = std::max (0.0f, s->output + s->outputStep);
                sumEL[k] += s->output * el[k];
                sumER[k] += s->output * er[k];
                sumLL[k] += s->output * ll[k];
                sumLR[k] += s->output * lr[k];
            }
            if (s->inputStep < 0) s->left -= n;
        }
        for (std::size_t k = 0; k < std::size_t (n); ++k)
        {
            earlyGlide += glide * (earlyWanted.load (std::memory_order_relaxed) - earlyGlide);
            lateGlide += glide * (lateWanted.load (std::memory_order_relaxed) - lateGlide);
            earlyGain += glide * (earlyGlide - earlyGain);
            lateGain += glide * (lateGlide - lateGain);
            const float tail = lateScale != nullptr ? lateGain * lateScale[done + int (k)] : lateGain;
            outL[done + int (k)] = earlyGain * sumEL[k] + tail * sumLL[k];
            outR[done + int (k)] = earlyGain * sumER[k] + tail * sumLR[k];
        }
        done += n;
    }
    for (int i = kSlots - 1; i > 0; --i)
        if (auto*& s = playing[std::size_t (i)]; s != nullptr && (s->output <= 0 || s->left <= 0) && s->inputStep < 0 && free())
        {
            retire (s);
            s = nullptr;
        }
}
}
