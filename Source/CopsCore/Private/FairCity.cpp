#include "FairCity.h"

#include "Police.h"
#include "SeededRandom.h"

namespace cr
{
    Balance CheckBalance(const City& city, int maxRoadblocks)
    {
        DynArray<Cop> cops;
        for (const int start : city.copStarts)
        {
            Cop cop;
            cop.at = start;
            cops.Add(cop);
        }
        const PolicePlan plan = PlanMinimumCut({city.graph, city.exits, city.bank, cops, maxRoadblocks}, nullptr);
        return plan.exitIsSafe ? Balance::TooEasy
             : plan.kind == PlanKind::Sealed ? Balance::Impossible
             : Balance::Fair;
    }

    FairCity GenerateFairCity(CitySettings settings, int maxRoadblocks, int maxAttempts)
    {
        FairCity result;
        SeededRandom nextSeeds(settings.seed);
        for (int attempt = 0; attempt < maxAttempts; ++attempt)
        {
            result.seed = settings.seed;
            result.city = GenerateCity(settings);
            const Balance balance = CheckBalance(result.city, maxRoadblocks);
            if (balance == Balance::Fair)
            {
                result.found = true;
                break;
            }
            ++(balance == Balance::TooEasy ? result.rejectedEasy : result.rejectedImpossible);
            settings.seed = nextSeeds.Next();
        }
        return result;
    }
}
