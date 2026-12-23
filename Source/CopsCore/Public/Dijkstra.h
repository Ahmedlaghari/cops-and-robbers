#pragma once

#include "CoreApi.h"
#include "Graph.h"

#include <climits>

namespace cr
{
    constexpr int Unreachable = INT_MAX;

    // A place to start from, and the time at which the search is there.
    struct StartPoint
    {
        int intersection;
        int time;
    };

    struct ShortestPaths
    {
        DynArray<int> time;     // fastest arrival at each intersection, or Unreachable
        DynArray<int> previous; // the intersection before it on that route, or -1 at a start

        // The intersections on the fastest route, from the start to "to".
        CR_API DynArray<int> RouteTo(int to) const;
    };

    // Dijkstra's algorithm with a binary heap: the fastest time to reach every
    // intersection from the nearest start. Many starts cost no more than one,
    // so a single run finds when ANY cop can reach each place. O(E log V).
    CR_API ShortestPaths Dijkstra(const Graph& graph, const DynArray<StartPoint>& starts);
}
