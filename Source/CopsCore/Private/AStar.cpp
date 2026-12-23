#include "AStar.h"

#include "BinaryHeap.h"

#include <cmath>

namespace cr
{
    AStar::AStar(const Graph& graph, const DynArray<Point>& positions) : graph(graph), positions(positions)
    {
        CR_ASSERT(graph.Num() == positions.Num());
        bool first = true;
        for (int a = 0; a < graph.Num(); ++a)
        {
            for (const Road& road : graph.RoadsFrom(a))
            {
                const double length = std::sqrt(static_cast<double>(DistanceSquared(positions[a], positions[road.to])));
                if (length > 0)
                {
                    const double ratio = road.time / length;
                    timePerLength = first || ratio < timePerLength ? ratio : timePerLength;
                    first = false;
                }
            }
        }
    }

    double AStar::Guess(int from, int goal) const
    {
        return std::sqrt(static_cast<double>(DistanceSquared(positions[from], positions[goal]))) * timePerLength;
    }

    AStarResult AStar::Find(const DynArray<StartPoint>& starts, int goal, bool useGuess) const
    {
        struct Visit
        {
            double estimate; // time so far + guess
            int time;
            int intersection;
            bool operator<(const Visit& other) const
            {
                if (estimate != other.estimate)
                {
                    return estimate < other.estimate;
                }
                // On a tie, prefer the one that is further along.
                return time != other.time ? time > other.time : intersection < other.intersection;
            }
        };

        DynArray<int> time, previous;
        time.Resize(graph.Num(), Unreachable);
        previous.Resize(graph.Num(), -1);
        const auto guess = [&](int at) { return useGuess ? Guess(at, goal) : 0.0; };

        BinaryHeap<Visit> heap;
        for (const StartPoint& start : starts)
        {
            if (start.time < time[start.intersection])
            {
                time[start.intersection] = start.time;
                heap.Push({start.time + guess(start.intersection), start.time, start.intersection});
            }
        }

        AStarResult result;
        while (!heap.IsEmpty())
        {
            const Visit visit = heap.Pop();
            if (visit.time > time[visit.intersection])
            {
                continue; // an old entry
            }
            ++result.expanded;
            if (visit.intersection == goal)
            {
                break;
            }
            for (const Road& road : graph.RoadsFrom(visit.intersection))
            {
                const int arrival = visit.time + road.time;
                if (arrival < time[road.to])
                {
                    time[road.to] = arrival;
                    previous[road.to] = visit.intersection;
                    heap.Push({arrival + guess(road.to), arrival, road.to});
                }
            }
        }

        if (time[goal] != Unreachable)
        {
            result.time = time[goal];
            ShortestPaths paths;
            paths.previous = std::move(previous);
            result.route = paths.RouteTo(goal);
        }
        return result;
    }
}
