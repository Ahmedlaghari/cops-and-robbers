#pragma once

#include "CoreApi.h"
#include "Graph.h"

namespace cr
{
    // One road on a path that the max-flow search filled. If "undo" is set, the
    // path goes backwards along an earlier route and takes that route off it.
    struct FlowStep
    {
        int from, to;
        bool undo;
    };

    // How many routes use a road, in one direction.
    struct RoadFlow
    {
        int from, to;
        int routes;
    };

    struct MinimumCut
    {
        bool possible = false; // false if some route has no blockable intersection
        int flow = 0;          // the max-flow, which equals the size of the cut

        // There can be several smallest cuts. These are the one closest to
        // the robber and the one closest to the exits (often the same).
        DynArray<int> nearRobber;
        DynArray<int> nearExits;

        // The path found by each max-flow search, from the robber to an exit.
        // If no cut is possible, nothing on the last path can be blocked.
        DynArray<DynArray<FlowStep>> searches;

        // The roads in use after the first few searches.
        CR_API DynArray<RoadFlow> FlowAfter(int searchCount) const;
    };

    // The fewest intersections to block so that nobody can get from "robber"
    // to any exit. Only intersections with canBlock set may be used, and the
    // robber's own intersection never is.
    CR_API MinimumCut FindMinimumCut(const Graph& graph, int robber, const DynArray<int>& exits, const DynArray<bool>& canBlock);
}
