#include "ScriptedRobber.h"

#include "RobberSearch.h"

namespace cr
{
    namespace
    {
        int NearestExit(const City& city, const DynArray<int>& time)
        {
            int nearest = city.exits[0];
            for (const int exit : city.exits)
            {
                nearest = time[exit] < time[nearest] ? exit : nearest;
            }
            return nearest;
        }

        ShortestPaths PathsFrom(const Graph& graph, int intersection)
        {
            DynArray<StartPoint> start;
            start.Add({intersection, 0});
            return Dijkstra(graph, start);
        }
    }

    int ChooseMove(const Game& game, RobberAI ai)
    {
        const City& city = game.GetCity();
        const PolicePlan& plan = game.Plan();
        if (ai == RobberAI::Minimax)
        {
            SearchSettings settings;
            settings.depth = 3;
            return SearchRobberMove(game, settings).move;
        }
        if (ai == RobberAI::Direct)
        {
            const ShortestPaths paths = PathsFrom(city.graph, game.Robber());
            return paths.RouteTo(NearestExit(city, paths.time))[1];
        }

        // Careful: for each possible move, find the exit with the best lead
        // over the police after making it. A positive lead cannot be beaten.
        int best = -1;
        int bestScore = 0;
        for (const Road& road : city.graph.RoadsFrom(game.Robber()))
        {
            const ShortestPaths paths = PathsFrom(city.graph, road.to);
            int lead = -Unreachable;
            for (const int exit : city.exits)
            {
                const int exitLead = plan.copTime[exit] - (road.time + paths.time[exit]);
                lead = exitLead > lead ? exitLead : lead;
            }
            int score = lead;
            if (!plan.IsSafeForRobber(road.to))
            {
                score -= 100000; // a cop can be there first, so only as a last resort
            }
            else if (road.to == game.PreviousRobber())
            {
                score -= 2 * city.spacing; // avoid going back and forth
            }
            if (best == -1 || score > bestScore)
            {
                best = road.to;
                bestScore = score;
            }
        }
        return best;
    }
}
