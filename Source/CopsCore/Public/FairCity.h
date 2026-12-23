#pragma once

#include "City.h"
#include "CoreApi.h"

namespace cr
{
    enum class Balance
    {
        Fair,
        TooEasy,   // an exit is inside the robber's safe area: just drive there
        Impossible // the police can seal the city before the robber moves
    };

    CR_API Balance CheckBalance(const City& city, int maxRoadblocks);

    struct FairCity
    {
        City city;
        std::uint64_t seed = 0; // the seed that was used in the end
        int rejectedEasy = 0;
        int rejectedImpossible = 0;
        bool found = false;     // false if no fair city turned up within the limit
    };

    // Tries the seed in the settings, then further seeds made from it, until
    // a city is fair.
    CR_API FairCity GenerateFairCity(CitySettings settings, int maxRoadblocks, int maxAttempts = 500);
}
