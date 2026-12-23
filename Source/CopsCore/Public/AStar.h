#pragma once

#include "CoreApi.h"
#include "Dijkstra.h"
#include "Geometry.h"

namespace cr
{
    struct AStarResult
    {
        DynArray<int> route; // from one of the starts to the goal, or empty if unreachable
        int time = Unreachable;
        int expanded = 0;    // junctions taken out of the heap and looked at
    };

    // A* search: the fastest route to ONE goal. It is Dijkstra, but the heap is
    // ordered by "time so far + a guess of the time left" instead of "time so
    // far". The guess pulls the search towards the goal, so it looks at fewer
    // junctions.
    //
    // The guess is the straight-line distance times the smallest time per
    // unit of length of any road. No route can beat that, so the guess never
    // says too much (admissible). For each road it also changes by no more
    // than the road's time (consistent), so like Dijkstra, a junction's time
    // is final when it leaves the heap, and the route found is the fastest.
    class AStar
    {
    public:
        CR_API AStar(const Graph& graph, const DynArray<Point>& positions);

        // With useGuess = false the guess is 0, which makes it Dijkstra that
        // stops at the goal. That is what we compare with.
        CR_API AStarResult Find(const DynArray<StartPoint>& starts, int goal, bool useGuess = true) const;

    private:
        double Guess(int from, int goal) const;

        const Graph& graph;
        const DynArray<Point>& positions;
        double timePerLength = 0; // the smallest over all roads
    };
}
