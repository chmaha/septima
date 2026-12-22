#include "M7Reverb.h"
#include "Random.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <thread>

using namespace reverb;
using Pair = std::array<std::vector<float>, 2>;

static int failures = 0;

static void report (bool good, const std::string& what)
{
    std::printf ("%s  %s\n", good ? "ok  " : "FAIL", what.c_str());
    failures += good ? 0 : 1;
}

static Controls hall (Algorithm a = Algorithm::v1)
{
    Controls c;
    c.algorithm = a;
    c.reverbTime = 2.2;
    c.size = 20;
    c.modulation = 4;
    c.earlyMix = c.reverbMix = 20;
    return c;
}

static Pair run (M7Reverb& r, const Pair& in, int block)
{
    const int total = int (in[0].size());
    Pair out { std::vector<float> (in[0].size()), std::vector<float> (in[0].size()) };
    for (int i = 0; i < total; i += block) r.process (in[0].data() + i, in[1].data() + i, out[0].data() + i, out[1].data() + i, std::min (block, total - i));
    return out;
}

static Pair noise (double rate, double seconds, double on)
{
    Random random { 5 };
    Pair x { std::vector<float> (std::size_t (rate * seconds)), std::vector<float> (std::size_t (rate * seconds)) };
    for (auto& c : x)
        for (std::size_t i = 0; i < std::size_t (rate * on); ++i) c[i] = 0.2f * float (2 * random.uniform() - 1);
    return x;
}

static double energy (const std::vector<float>& x, double from, double to, double rate)
{
    double e = 1e-30;
    for (auto i = std::size_t (from * rate); i < std::min (x.size(), std::size_t (to * rate)); ++i) e += double (x[i]) * x[i];
    return e / (to - from);
}

static double highest (const std::vector<float>& x, std::size_t from, std::size_t to)
{
    double p = 0;
    for (std::size_t i = from + 3; i < to; ++i) p = std::max (p, std::abs (double (x[i]) - 3 * x[i - 1] + 3 * x[i - 2] - x[i - 3]));
    return p;
}

int main (int argc, char** argv)
{
    const double mostLoad = argc > 1 ? std::atof (argv[1]) : 25;
    char text[256];
    const Algorithm all[] { Algorithm::v1, Algorithm::v2, Algorithm::nonlinear };
    const char* names[] { "V1", "V2", "NonLin" };

    for (int a = 0; a < 3; ++a)
    {
        auto c = hall (all[a]);
        c.delayDb = -10;
        const auto in = noise (48000, 1.0, 0.2);
        M7Reverb x, y;
        x.prepare (48000, c);
        y.prepare (48000, c);
        const auto p = run (x, in, 64), q = run (y, in, 1777);
        double worst = 0;
        for (std::size_t i = 0; i < p[0].size(); ++i) worst = std::max (worst, double (std::abs (p[0][i] - q[0][i])));
        std::snprintf (text, sizeof text, "%s block size 64 against 1777, largest difference %.2g", names[a], worst);
        report (worst < 1e-5, text);
    }

    for (int a = 0; a < 2; ++a)
        for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            M7Reverb r;
            r.prepare (rate, hall (all[a]));
            const auto out = run (r, noise (rate, 2.6, 0.5), 512);
            const double fall = 10 * std::log10 (energy (out[0], 0.8, 1.0, rate) / energy (out[0], 2.0, 2.2, rate)), rt = 60 * 1.2 / fall;
            std::snprintf (text, sizeof text, "%s at %.0f Hz broadband decay %.2f s", names[a], rate, rt);
            report (std::isfinite (rt) && rt > 1.7 && rt < 2.6, text);
        }

    for (int a = 0; a < 3; ++a)
        for (const double rate : { 48000.0, 96000.0 })
        {
            auto c = hall (all[a]);
            c.delayDb = -10;
            M7Reverb r;
            r.prepare (rate, c);
            const auto in = noise (rate, 4, 4);
            const auto t = std::clock();
            run (r, in, 128);
            const double load = 25.0 * double (std::clock() - t) / CLOCKS_PER_SEC;
            std::snprintf (text, sizeof text, "%s at %.0f Hz uses %.1f %% of one core", names[a], rate, load);
            report (load < mostLoad, text);
        }

    {
        Pair in { std::vector<float> (48000 * 4), std::vector<float> (48000 * 4) };
        for (std::size_t i = 0; i < in[0].size(); ++i) in[0][i] = in[1][i] = 0.3f * float (std::sin (2 * 3.14159265358979 * 220 * double (i) / 48000));
        const auto measure = [&] (auto alter) {
            auto c = hall();
            M7Reverb r;
            r.prepare (48000, c);
            Pair out { std::vector<float> (in[0].size()), std::vector<float> (in[0].size()) };
            for (int i = 0; i < 48000 * 4; i += 96)
            {
                if (i == 96 * 1250) { alter (c); r.change (c); }
                r.process (in[0].data() + i, in[1].data() + i, out[0].data() + i, out[1].data() + i, 96);
            }
            return highest (out[0], 119000, 180000) / highest (out[0], 60000, 119000);
        };
        const std::pair<const char*, double> steps[] {
            { "reverb time", measure ([] (Controls& c) { c.reverbTime = 5; }) },
            { "size", measure ([] (Controls& c) { c.size = 5; }) },
            { "early select", measure ([] (Controls& c) { c.earlySelect = 22; }) },
            { "algorithm", measure ([] (Controls& c) { c.algorithm = Algorithm::v2; }) },
            { "pre-delay", measure ([] (Controls& c) { c.preDelayMs = 120; }) },
            { "early mix to lowest", measure ([] (Controls& c) { c.earlyMix = 0; }) },
        };
        for (const auto& [name, ratio] : steps)
        {
            std::snprintf (text, sizeof text, "%s changed under a held tone, roughness %.2f times steady", name, ratio);
            report (ratio < 4, text);
        }
    }

    {
        M7Reverb r;
        auto c = hall();
        r.prepare (48000, c);
        std::atomic<bool> done { false };
        int changes = 0;
        std::thread hands ([&] {
            Random random { 77 };
            while (! done)
            {
                c.algorithm = all[int (3 * random.uniform())];
                c.reverbTime = 0.1 * std::pow (300.0, random.uniform());
                c.size = 30 * random.uniform();
                c.preDelayMs = 500 * random.uniform();
                c.diffusion = 10 * random.uniform();
                c.density = 10 * random.uniform();
                c.modulation = -1 + 11 * random.uniform();
                c.rolloffHz = 80 * std::pow (350.0, random.uniform());
                c.hfMultiply = 0.2 + 0.8 * random.uniform();
                c.hfCrossoverHz = 200 * std::pow (80.0, random.uniform());
                c.lfMultiply = 0.2 + 3.8 * random.uniform();
                c.lfCrossoverHz = 80 * std::pow (60.0, random.uniform());
                c.vlfCutDb = -20 * random.uniform();
                c.earlySelect = int (32 * random.uniform());
                c.earlyRolloffHz = 80 * std::pow (250.0, random.uniform());
                c.delayMs = 100 + 900 * random.uniform();
                c.delayDb = -21 + 15 * random.uniform();
                c.delayModulation = 10 * random.uniform();
                r.change (c);
                r.collect();
                ++changes;
                std::this_thread::sleep_for (std::chrono::milliseconds (3));
            }
        });
        const auto in = noise (48000, 40, 40);
        const auto out = run (r, in, 128);
        done = true;
        hands.join();
        double peak = 0;
        bool finite = true;
        for (const auto& ch : out)
            for (const float v : ch)
            {
                finite = finite && std::isfinite (v);
                peak = std::max (peak, double (std::abs (v)));
            }
        std::snprintf (text, sizeof text, "%d random settings while playing, peak %.1f from input 0.2", changes, peak);
        report (finite && peak < 20 && changes > 50, text);
    }
    // Turning each knob
    {
        struct Knob
        {
            const char* name;
            double lo, hi;
            void (*set) (Controls&, double);
        };
        const std::vector<Knob> knobs {
            { "Reverb time", -1, 3.2, [] (Controls& c, double x) { c.reverbTime = std::exp (x); } },
            { "Size", 0, 30, [] (Controls& c, double x) { c.size = x; } },
            { "Pre delay", 0, 400, [] (Controls& c, double x) { c.preDelayMs = x; } },
            { "Diffusion", 0, 10, [] (Controls& c, double x) { c.diffusion = x; } },
            { "Density", 0, 10, [] (Controls& c, double x) { c.density = x; } },
            { "Modulation", -1, 10, [] (Controls& c, double x) { c.modulation = x; } },
            { "Rolloff", 6, 10, [] (Controls& c, double x) { c.rolloffHz = std::exp (x); } },
            { "HF RT mult", 0.2, 1, [] (Controls& c, double x) { c.hfMultiply = x; } },
            { "LF RT mult", 0.2, 4, [] (Controls& c, double x) { c.lfMultiply = x; } },
            { "VLF cut", -21, 0, [] (Controls& c, double x) { c.vlfCutDb = x; } },
            { "Early rolloff", 5, 9.9, [] (Controls& c, double x) { c.earlyRolloffHz = std::exp (x); } },
            { "Early select", 0, 31, [] (Controls& c, double x) { c.earlySelect = int (x); } },
            { "Delay time", 100, 1000, [] (Controls& c, double x) { c.delayDb = -8; c.delayMs = x; } },
            { "Delay level", -21, -6, [] (Controls& c, double x) { c.delayDb = x; } },
            { "Delay modulation", 0, 10, [] (Controls& c, double x) { c.delayDb = -8; c.delayModulation = x; } },
        };
        struct Result
        {
            double dip = 1e9, bump = -1e9, rough = -1e9;
        };
        const std::size_t count = 48000 * 5;
        Pair in { std::vector<float> (count), std::vector<float> (count) }, tone = in;
        Random random { 9 };
        for (auto& ch : in)
            for (double z = 0; auto& v : ch) v = float (0.2 * (z = 0.9 * z + random.uniform() - 0.5));
        for (auto& ch : tone)
            for (std::size_t i = 0; i < count; ++i) ch[i] = 0.3f * float (std::sin (2 * 3.14159265358979 * 220 * double (i) / 48000));
        const auto play = [] (Controls c, const Pair& x, const Knob* knob) {
            M7Reverb r;
            r.prepare (48000, c);
            Pair out { std::vector<float> (x[0].size()), std::vector<float> (x[0].size()) };
            for (std::size_t i = 0; i + 128 <= x[0].size(); i += 128)
            {
                const double t = double (i) / 48000;
                if (knob != nullptr && (i / 128) % 6 == 0 && t > 2.5 && t < 4)
                {
                    knob->set (c, knob->lo + (knob->hi - knob->lo) * (t < 3.25 ? t - 2.5 : 4 - t) / 0.75);
                    r.change (c);
                    r.collect();
                }
                r.process (x[0].data() + i, x[1].data() + i, out[0].data() + i, out[1].data() + i, 128);
            }
            return out;
        };
        const auto levels = [] (const Pair& x, double& low, double& high) {
            for (std::size_t i = 48000 * 5 / 2; i + 2400 <= x[0].size(); i += 2400)
            {
                double e = 1e-20;
                for (const auto& ch : x)
                    for (std::size_t k = i; k < i + 2400; ++k) e += double (ch[k]) * ch[k];
                low = std::min (low, 10 * std::log10 (e / 4800));
                high = std::max (high, 10 * std::log10 (e / 4800));
            }
        };
        const auto treble = [] (const Pair& x) {
            double e = 1e-20;
            for (const auto& ch : x)
            {
                std::vector<double> y (ch.begin(), ch.end());
                for (int pass = 0; pass < 4; ++pass)
                    for (double z = 0, last = 0; auto& v : y)
                    {
                        z = 0.7209 * (z + v - last);
                        last = v;
                        v = z;
                    }
                for (std::size_t i = 120000; i < 200000; ++i) e += y[i] * y[i];
            }
            return 10 * std::log10 (e / 160000);
        };
        std::vector<Result> results (2 * knobs.size());
        std::atomic<std::size_t> next { 0 };
        std::vector<std::thread> pool;
        for (int w = 0; w < 10; ++w)
            pool.emplace_back ([&] {
                for (std::size_t i; (i = next++) < results.size();)
                {
                    const auto& knob = knobs[i / 2];
                    auto& r = results[i];
                    double low = 1e9, high = -1e9, still = -1e9, dragLow = 1e9, dragHigh = -1e9;
                    auto c = hall (all[i % 2]);
                    for (const double at : { 0.0, 0.5, 1.0 })
                    {
                        knob.set (c, knob.lo + at * (knob.hi - knob.lo));
                        levels (play (c, in, nullptr), low, high);
                        still = std::max (still, treble (play (c, tone, nullptr)));
                    }
                    knob.set (c, knob.lo);
                    levels (play (c, in, &knob), dragLow, dragHigh);
                    r = { dragLow - low, dragHigh - high, treble (play (c, tone, &knob)) - still };
                }
            });
        for (auto& t : pool) t.join();
        for (std::size_t i = 0; i < results.size(); ++i)
        {
            const auto& r = results[i];
            std::snprintf (text, sizeof text, "%s turned on %s: lowest %+.1f dB, highest %+.1f dB, roughness %+.1f dB against still", knobs[i / 2].name, names[i % 2], r.dip, r.bump, r.rough);
            report (r.dip > -2.5 && r.bump < 2.5 && r.rough < 6, text);
        }
    }
    std::printf ("%d failed\n", failures);
    return failures == 0 ? 0 : 1;
}
