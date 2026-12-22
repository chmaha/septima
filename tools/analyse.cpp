#include "M7Reverb.h"

#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <numbers>
#include <sstream>
#include <thread>

using namespace reverb;

constexpr int kRate = 48000;
constexpr std::array<double, 9> kBands { 63, 125, 250, 500, 1000, 2000, 4000, 8000, 14000 };
constexpr std::array<double, 21> kEdges { 0, 10, 20, 30, 40, 50, 65, 80, 100, 125, 150, 200, 250, 300, 400, 500, 650, 800, 1000, 1500, 2000 };
constexpr std::size_t kSignals = 7;
using Cube = std::array<float, kSignals * kBands.size() * (kEdges.size() - 1)>;
using Quad = std::array<std::vector<float>, 4>;

struct Program
{
    std::string name;
    Controls c;
};

Cube measure (const Quad& quad)
{
    std::array<std::vector<float>, kSignals> x { quad[0], quad[1], quad[2], quad[3], quad[0], quad[1], {} };
    x[6].resize (quad[0].size());
    for (std::size_t n = 0; n < quad[0].size(); ++n)
    {
        x[4][n] += quad[2][n];
        x[5][n] += quad[3][n];
        x[6][n] = x[4][n] + x[5][n];
    }
    Cube out {};
    std::size_t at = 0;
    for (const auto& path : x)
        for (double hz : kBands)
        {
            std::array<Biquad, 4> f;
            const double low = hz / std::numbers::sqrt2, high = std::min (hz * std::numbers::sqrt2, 0.45 * kRate);
            for (int i = 0; i < 4; ++i)
            {
                const double k = std::tan (std::numbers::pi * (i < 2 ? low : high) / kRate), q = i % 2 ? 1.3066 : 0.5412, n = 1 / (1 + k / q + k * k);
                f[std::size_t (i)] = i < 2 ? Biquad { n, -2 * n, n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n } : Biquad { k * k * n, 2 * k * k * n, k * k * n, 2 * (k * k - 1) * n, (1 - k / q + k * k) * n };
            }
            std::array<std::array<double, 2>, 4> s {};
            std::size_t n = 0;
            for (std::size_t w = 0; w + 1 < kEdges.size(); ++w)
            {
                double e = 0;
                const auto end = std::min (path.size(), std::size_t (kEdges[w + 1] * kRate / 1000));
                for (; n < end; ++n)
                {
                    double v = path[n];
                    for (std::size_t i = 0; i < 4; ++i)
                    {
                        const double y = f[i].b0 * v + s[i][0];
                        s[i][0] = f[i].b1 * v - f[i].a1 * y + s[i][1];
                        s[i][1] = f[i].b2 * v - f[i].a2 * y;
                        v = y;
                    }
                    e += v * v;
                }
                out[at++] = float (e);
            }
        }
    return out;
}

Quad renderCore (Controls c, const Laws& laws, bool early, double seconds)
{
    const int total = int (seconds * kRate);
    Quad out;
    const float ge = float (std::pow (10.0, (c.earlyMix - 20) / 20)), gl = float (std::pow (10.0, (c.reverbMix - 20) / 20));
    auto core = std::make_unique<Core>();
    core->prepare (kRate, c, laws);
    for (std::size_t run = 0; run < 2; ++run)
    {
        std::vector<float> in (std::size_t (total), 0.0f), none (in), el (in), er (in), ll (in), lr (in);
        in[0] = 1;
        core->reset();
        if (const char* wait = std::getenv ("WAIT"))
        {
            std::vector<float> a (std::size_t (std::atof (wait) * kRate), 0.0f), b (a), d (a), e (a), f (a);
            core->process (a.data(), a.data(), b.data(), d.data(), e.data(), f.data(), int (a.size()));
        }
        core->process (run == 0 ? in.data() : none.data(), run == 0 ? none.data() : in.data(), el.data(), er.data(), ll.data(), lr.data(), total);
        for (auto* v : { &el, &er })
            for (auto& x : *v) x *= ge;
        for (auto* v : { &ll, &lr })
            for (auto& x : *v) x *= gl;
        out[2 * run] = std::move (early ? el : ll);
        out[2 * run + 1] = std::move (early ? er : lr);
    }
    return out;
}

Quad render (const Controls& c, const Laws& laws, bool early, double seconds, bool shift)
{
    if (shift) return renderCore (c, laws, early, seconds);
    const auto s = engineSettings (c, laws);
    const int total = int (seconds * kRate), delay = shift ? int (s.lateDelayMs * kRate / 1000) : 0;
    Quad out;
    EarlyField field;
    LateEngine tail;
    if (early) field.prepare (kRate, s.early);
    else tail.prepare (kRate, s.late);
    for (int run = 0; run < 2; ++run)
    {
        std::vector<float> in (std::size_t (total), 0.0f), none (std::size_t (total), 0.0f), l (std::size_t (total), 0.0f), r (std::size_t (total), 0.0f);
        in[0] = 1;
        const float *a = run == 0 ? in.data() : none.data(), *b = run == 0 ? none.data() : in.data();
        if (early)
        {
            field.reset();
            field.process (a, b, l.data(), r.data(), total);
        }
        else
        {
            tail.reset();
            tail.process (a, b, l.data(), r.data(), total);
            if (delay > 0)
                for (auto* v : { &l, &r })
                {
                    std::rotate (v->begin(), v->end() - std::min (delay, total), v->end());
                    std::fill_n (v->begin(), std::min (delay, total), 0.0f);
                }
        }
        out[std::size_t (2 * run)] = std::move (l);
        out[std::size_t (2 * run + 1)] = std::move (r);
    }
    return out;
}

unsigned threadCount()
{
    const char* wanted = std::getenv ("THREADS");
    return wanted ? unsigned (std::max (1, std::atoi (wanted))) : std::clamp (std::thread::hardware_concurrency(), 3u, 16u) - 2;
}

template <typename Work>
void spread (std::size_t count, Work work)
{
    std::atomic<std::size_t> next { 0 };
    std::vector<std::jthread> threads;
    for (unsigned t = 0; t < threadCount(); ++t)
        threads.emplace_back ([&] { for (std::size_t i; (i = next++) < count;) work (i); });
}

std::vector<Program> readPrograms (const std::string& path)
{
    std::ifstream file (path);
    std::vector<Program> out;
    for (std::string line; std::getline (file, line);)
    {
        const auto tab = line.find ('\t');
        Program p;
        p.name = line.substr (0, tab);
        std::istringstream s (line.substr (tab + 1));
        int algorithm;
        auto& c = p.c;
        s >> algorithm >> c.reverbTime >> c.size >> c.preDelayMs >> c.diffusion >> c.density >> c.modulation >> c.rolloffHz >> c.hfMultiply >> c.hfCrossoverHz >> c.lfMultiply >> c.lfCrossoverHz
          >> c.vlfCutDb >> c.earlyMix >> c.reverbMix >> c.earlyRolloffHz >> c.earlySelect >> c.delayMs >> c.delayDb >> c.delayModulation;
        c.algorithm = Algorithm (algorithm);
        if (! s.fail()) out.push_back (p);
    }
    return out;
}

int main (int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "files")
    {
        std::vector<std::string> names (argv + 3, argv + argc);
        std::vector<Cube> cubes (names.size());
        spread (names.size(), [&] (std::size_t i) {
            std::ifstream f (names[i], std::ios::binary);
            Quad x;
            float v[4];
            while (f.read (reinterpret_cast<char*> (v), sizeof v))
                for (std::size_t k = 0; k < 4; ++k) x[k].push_back (v[k]);
            cubes[i] = measure (x);
        });
        std::ofstream (argv[2], std::ios::binary).write (reinterpret_cast<const char*> (cubes.data()), std::streamsize (cubes.size() * sizeof (Cube)));
        return 0;
    }
    if (mode == "serve")
    {
        const auto programs = readPrograms (argv[2]);
        std::fprintf (stderr, "%zu programs\n", programs.size());
        Laws laws = factoryLaws();
        for (std::string line; std::getline (std::cin, line);)
        {
            std::istringstream s (line);
            std::string word, part;
            double seconds = 1;
            s >> word;
            if (word == "set")
            {
                std::string name;
                double value;
                while (s >> name >> value)
                    if (auto* p = laws.find (name)) *p = value;
                    else std::fprintf (stderr, "unknown %s\n", name.c_str());
            }
            else if (word == "run")
            {
                s >> part >> seconds;
                std::vector<std::size_t> which;
                for (std::size_t i; s >> i;) which.push_back (i);
                std::vector<Cube> cubes (which.size());
                spread (which.size(), [&] (std::size_t i) { cubes[i] = measure (render (programs[which[i]].c, laws, part == "early", seconds, false)); });
                std::fwrite (cubes.data(), sizeof (Cube), cubes.size(), stdout);
                std::fflush (stdout);
            }
            else if (word == "dump")
            {
                std::string folder, parts;
                s >> seconds >> folder >> parts;
                spread (programs.size(), [&] (std::size_t i) {
                    for (const bool early : { true, false })
                    {
                        if (! parts.empty() && parts != (early ? "early" : "late")) continue;
                        const double wanted = early ? 0.6 : std::clamp (1.6 * programs[i].c.reverbTime * std::max (1.0, programs[i].c.lfMultiply) + 0.5, 1.0, seconds);
                        const auto x = render (programs[i].c, laws, early, wanted, true);
                        std::vector<float> flat (4 * x[0].size());
                        for (std::size_t n = 0; n < x[0].size(); ++n)
                            for (std::size_t k = 0; k < 4; ++k) flat[4 * n + k] = x[k][n];
                        std::ofstream (folder + "/" + std::to_string (i) + (early ? ".h" : ".t"), std::ios::binary).write (reinterpret_cast<const char*> (flat.data()), std::streamsize (flat.size() * sizeof (float)));
                    }
                });
                std::fputs ("ok\n", stdout);
                std::fflush (stdout);
            }
            else if (word == "wav")
            {
                std::size_t i;
                std::string path;
                s >> part >> seconds >> i >> path;
                const auto x = render (programs[i].c, laws, part == "early", seconds, true);
                std::ofstream f (path, std::ios::binary);
                for (std::size_t n = 0; n < x[0].size(); ++n)
                    for (const auto& p : x) f.write (reinterpret_cast<const char*> (&p[n]), sizeof (float));
                f.close();
                std::fputs ("ok\n", stdout);
                std::fflush (stdout);
            }
        }
        return 0;
    }
    std::cerr << "analyse files <out> <quad.f32 ...> | analyse serve <programs.tsv>\n";
    return 1;
}
