#pragma once

#include "DynArray.h"

namespace cr
{
    struct Road
    {
        int to;
        int time; // travel time, always positive
    };

    // Road network as an adjacency list: for each intersection, the roads that
    // leave it. Memory is O(V + E). A matrix would need V * V cells, nearly
    // all empty, because an intersection has only a few roads.
    class Graph
    {
    public:
        Graph() = default;
        explicit Graph(int intersections) { roads.Resize(intersections); }

        int Num() const { return roads.Num(); }

        // Roads can be used in both directions.
        void AddRoad(int a, int b, int time)
        {
            CR_ASSERT(a != b && time > 0);
            roads[a].Add({b, time});
            roads[b].Add({a, time});
        }

        const DynArray<Road>& RoadsFrom(int intersection) const { return roads[intersection]; }

        // The travel time of the road from a to b, or -1 if there is none.
        int RoadTime(int a, int b) const
        {
            for (const Road& road : roads[a])
            {
                if (road.to == b)
                {
                    return road.time;
                }
            }
            return -1;
        }

    private:
        DynArray<DynArray<Road>> roads;
    };
}
