#include "MinimumCut.h"

#include "MaxFlow.h"

namespace cr
{
    DynArray<RoadFlow> MinimumCut::FlowAfter(int searchCount) const
    {
        DynArray<RoadFlow> roads;
        for (int i = 0; i < searchCount; ++i)
        {
            for (const FlowStep& step : searches[i])
            {
                // Undoing a -> b is a step from b to a.
                const int from = step.undo ? step.to : step.from;
                const int to = step.undo ? step.from : step.to;
                int index = 0;
                while (index < roads.Num() && (roads[index].from != from || roads[index].to != to))
                {
                    ++index;
                }
                if (index == roads.Num())
                {
                    roads.Add({from, to, 0});
                }
                roads[index].routes += step.undo ? -1 : 1;
                if (roads[index].routes == 0)
                {
                    roads.RemoveAtSwap(index);
                }
            }
        }
        return roads;
    }

    MinimumCut FindMinimumCut(const Graph& graph, int robber, const DynArray<int>& exits, const DynArray<bool>& canBlock)
    {
        // Max-flow cuts pipes, but we want to block intersections. So each
        // intersection becomes two nodes, "in" and "out", joined by a pipe.
        // Cutting that pipe means blocking the intersection, so it has room
        // for 1 if we may block it and is unlimited if we may not. Roads are
        // unlimited too, so they are never cut.
        const auto in = [](int intersection) { return 2 * intersection; };
        const auto out = [](int intersection) { return 2 * intersection + 1; };
        const int sink = 2 * graph.Num();

        FlowNetwork network(2 * graph.Num() + 1);
        for (int i = 0; i < graph.Num(); ++i)
        {
            network.AddPipe(in(i), out(i), canBlock[i] && i != robber ? 1 : FlowNetwork::Infinite);
            for (const Road& road : graph.RoadsFrom(i))
            {
                network.AddPipe(out(i), in(road.to), FlowNetwork::Infinite);
            }
        }
        for (const int exit : exits)
        {
            network.AddPipe(out(exit), sink, FlowNetwork::Infinite);
        }

        MinimumCut cut;
        cut.flow = network.MaxFlow(out(robber), sink);
        cut.possible = cut.flow < FlowNetwork::Infinite;
        for (const DynArray<int>& path : network.Paths())
        {
            // Roads join an "out" to an "in". Going the other way is undoing.
            DynArray<FlowStep> steps;
            for (int i = 1; i < path.Num() - 1; ++i)
            {
                if (path[i - 1] / 2 != path[i] / 2)
                {
                    steps.Add({path[i - 1] / 2, path[i] / 2, path[i] == out(path[i] / 2)});
                }
            }
            cut.searches.Add(std::move(steps));
        }
        if (!cut.possible)
        {
            return cut;
        }
        const DynArray<bool> fromRobber = network.ReachableFrom(out(robber));
        const DynArray<bool> toExit = network.CanReach(sink);
        for (int i = 0; i < graph.Num(); ++i)
        {
            if (fromRobber[in(i)] && !fromRobber[out(i)])
            {
                cut.nearRobber.Add(i);
            }
            if (!toExit[in(i)] && toExit[out(i)])
            {
                cut.nearExits.Add(i);
            }
        }
        return cut;
    }
}
