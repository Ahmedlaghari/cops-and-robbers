#pragma once

#include <cstdint>

namespace cr
{
    // Scrambles a number so that similar inputs give very different outputs
    // (the final step of the SplitMix64 generator). Used for random numbers
    // and for hashing.
    inline std::uint64_t MixBits(std::uint64_t x)
    {
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }
}
