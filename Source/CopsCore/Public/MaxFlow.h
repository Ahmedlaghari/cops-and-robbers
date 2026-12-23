#pragma once

#include "CoreApi.h"
#include "DynArray.h"

namespace cr
{
    // Network of one-way pipes. MaxFlow finds how much can flow from the
    // source to the sink (Edmonds-Karp): use BFS to find a shortest path with
    // room left, fill it, and repeat until no path is left.
    //
    // Each pipe has a twin going the other way. Pushing flow through a pipe
    // adds room to its twin, which lets a later path undo a bad choice.
    //
    // Each BFS is O(E), and we need at most one per unit of flow, so the cost
    // is O(flow * E) here.
    class FlowNetwork
    {
    public:
        static constexpr int Infinite = 1000000;

        CR_API explicit FlowNetwork(int nodes);
        CR_API void AddPipe(int from, int to, int capacity);

        // Returns at least Infinite if there is a path with no limit.
        CR_API int MaxFlow(int source, int sink);

        // The nodes of each path that MaxFlow filled, in the order it found them.
        const DynArray<DynArray<int>>& Paths() const { return paths; }

        // After MaxFlow: which nodes can still be reached from the source,
        // and which can still reach the sink, using the room that is left.
        // Max-flow = min-cut: the full pipes leaving the first set, or
        // entering the second, are a smallest cut.
        CR_API DynArray<bool> ReachableFrom(int source) const;
        CR_API DynArray<bool> CanReach(int sink) const;

    private:
        struct Pipe
        {
            int to;
            int room; // capacity that is not used yet
        };

        // Pipes are stored in pairs, so the twin of pipe i is pipe i ^ 1.
        DynArray<Pipe> pipes;
        DynArray<DynArray<int>> pipesFrom; // pipe numbers leaving each node
        DynArray<DynArray<int>> paths;
    };
}
