#pragma once

#include <cstdint>

namespace reverb
{
struct Random
{
    std::uint64_t state;

    std::uint64_t next()
    {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }

    double uniform() { return double (next() >> 11) * 0x1.0p-53; }
    float sign() { return next() >> 63 ? 1.0f : -1.0f; }
};
}
