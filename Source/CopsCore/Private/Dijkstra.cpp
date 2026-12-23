#include "Dijkstra.h"

#include "ArrayStack.h"
#include "BinaryHeap.h"

namespace cr
{
    DynArray<int> ShortestPaths::RouteTo(int to) const
    {
        // Walking back from the end gives the route in reverse, so a stack
        // turns it round.
        ArrayStack<int> backwards;
        for (int at = to; at != -1; at = previous[at])
        {
            backwards.Push(at);
        }
        DynArray<int> route;
        while (!backwards.IsEmpty())
        {
            route.Add(backwards.Pop());
        }
        return route;
    }

    ShortestPaths Dijkstra(const Graph& graph, const DynArray<StartPoint>& starts)
    {
        struct Visit
        {
            int time;
            int intersection;
            bool operator<(const Visit& other) const
            {
                return time != other.time ? time < other.time : intersection < other.intersection;
            }
        };

        ShortestPaths paths;
        paths.time.Resize(graph.Num(), Unreachable);
        paths.previous.Resize(graph.Num(), -1);

        BinaryHeap<Visit> heap;
        for (const StartPoint& start : starts)
        {
            if (start.time < paths.time[start.intersection])
            {
                paths.time[start.intersection] = start.time;
                heap.Push({start.time, start.intersection});
            }
        }
        while (!heap.IsEmpty())
        {
            const Visit visit = heap.Pop();
            if (visit.time > paths.time[visit.intersection])
            {
                continue; // an old entry: we found a faster way since adding it
            }
            for (const Road& road : graph.RoadsFrom(visit.intersection))
            {
                const int arrival = visit.time + road.time;
                if (arrival < paths.time[road.to])
                {
                    paths.time[road.to] = arrival;
                    paths.previous[road.to] = visit.intersection;
                    heap.Push({arrival, road.to});
                }
            }
        }
        return paths;
    }
}
