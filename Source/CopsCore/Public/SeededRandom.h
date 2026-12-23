#pragma once

#include "BitMix.h"
#include "CoreAssert.h"

#include <cstdint>

namespace cr
{
    // Random numbers from a seed (SplitMix64). The same seed always gives the
    // same numbers, on every computer, which is what makes a city repeatable.
    // Every call is O(1).
    class SeededRandom
    {
    public:
        explicit SeededRandom(std::uint64_t seed) : state(seed) {}

        std::uint64_t Next()
        {
            state += 0x9E3779B97F4A7C15ull;
            return MixBits(state);
        }

        // Whole number from min to max, including both ends.
        int NextInt(int min, int max)
        {
            CR_ASSERT(min <= max);
            const std::uint64_t range = static_cast<std::uint64_t>(static_cast<std::int64_t>(max) - min) + 1;
            // Plain "Next() % range" slightly favours small results, so throw
            // away the few values at the top that cause it.
            const std::uint64_t limit = UINT64_MAX - UINT64_MAX % range;
            std::uint64_t value = Next();
            while (value >= limit)
            {
                value = Next();
            }
            return static_cast<int>(min + static_cast<std::int64_t>(value % range));
        }

        // Decimal number from 0 up to, but not including, 1.
        double NextDouble()
        {
            // A double holds 53 bits exactly, so use the top 53 bits.
            return static_cast<double>(Next() >> 11) / 9007199254740992.0; // 2^53
        }

        // Decimal number from min up to max.
        double NextDouble(double min, double max)
        {
            return min + (max - min) * NextDouble();
        }

    private:
        std::uint64_t state;
    };
}
