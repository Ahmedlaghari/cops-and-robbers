// The police algorithms, compared with brute force on small inputs.

#include "ArrayStack.h"
#include "Dijkstra.h"
#include "HashSet.h"
#include "Hungarian.h"
#include "MinimumCut.h"
#include "SeededRandom.h"
#include "TestFramework.h"
#include "TestHelpers.h"

#include <climits>

using namespace cr;
using test::Contains;
using test::Max;
using test::Min;

namespace
{
    Graph RandomGraph(int count, int roads, SeededRandom& random)
    {
        Graph graph(count);
        for (int i = 0; i < roads; ++i)
        {
            const int a = random.NextInt(0, count - 1);
            const int b = random.NextInt(0, count - 1);
            if (a != b && graph.RoadTime(a, b) == -1) { graph.AddRoad(a, b, random.NextInt(1, 20)); }
        }
        return graph;
    }

    // Depth-first search that does not pass through a blocked intersection.
    bool CanEscape(const Graph& graph, int robber, const DynArray<int>& exits, const HashSet<int>& blocked)
    {
        DynArray<bool> seen;
        seen.Resize(graph.Num(), false);
        ArrayStack<int> todo;
        todo.Push(robber);
        seen[robber] = true;
        while (!todo.IsEmpty())
        {
            const int at = todo.Pop();
            if (Contains(exits, at)) { return true; }
            for (const Road& road : graph.RoadsFrom(at))
            {
                if (!seen[road.to] && !blocked.Contains(road.to)) { seen[road.to] = true; todo.Push(road.to); }
            }
        }
        return false;
    }

    // The routes left after some searches must really be that many routes from
    // the robber to the exits, and use each blockable intersection once at most.
    bool FlowIsCorrect(const MinimumCut& cut, int searches, const Graph& graph, int robber, const DynArray<int>& exits, const DynArray<bool>& canBlock)
    {
        DynArray<int> into, outOf;
        into.Resize(graph.Num(), 0);
        outOf.Resize(graph.Num(), 0);
        for (const RoadFlow& road : cut.FlowAfter(searches))
        {
            if (road.routes <= 0 || graph.RoadTime(road.from, road.to) == -1) { return false; }
            outOf[road.from] += road.routes;
            into[road.to] += road.routes;
        }
        int arrived = 0;
        for (int i = 0; i < graph.Num(); ++i)
        {
            const int stay = into[i] - outOf[i];
            if (i == robber)
            {
                if (stay != -searches) { return false; }
                continue;
            }
            const bool isExit = Contains(exits, i);
            if (stay < 0 || (stay > 0 && !isExit) || (canBlock[i] && into[i] > 1)) { return false; }
            arrived += stay;
        }
        return arrived == searches;
    }

    // Brute force: gives each row from "row" on every free column in turn
    // (backtracking), and keeps the smallest total.
    void TryEveryAssignment(const DynArray<DynArray<int>>& cost, int row, long long total, DynArray<bool>& columnUsed, long long& best)
    {
        if (row == cost.Num())
        {
            best = Min(best, total);
            return;
        }
        for (int c = 0; c < columnUsed.Num(); ++c)
        {
            if (columnUsed[c]) { continue; }
            columnUsed[c] = true;
            TryEveryAssignment(cost, row + 1, total + cost[row][c], columnUsed, best);
            columnUsed[c] = false;
        }
    }
}

TEST(DijkstraMatchesBellmanFord)
{
    SeededRandom random(20);
    for (int round = 0; round < 400; ++round)
    {
        const int count = random.NextInt(1, 40);
        const Graph graph = RandomGraph(count, random.NextInt(0, 80), random);
        DynArray<StartPoint> starts;
        DynArray<int> expected;
        expected.Resize(count, Unreachable);
        for (int i = random.NextInt(1, 4); i > 0; --i)
        {
            const int at = random.NextInt(0, count - 1);
            const int time = random.NextInt(0, 15);
            starts.Add({at, time});
            expected[at] = Min(expected[at], time);
        }
        for (int pass = 0; pass < count; ++pass)
        {
            for (int a = 0; a < count; ++a)
            {
                if (expected[a] == Unreachable) { continue; }
                for (const Road& road : graph.RoadsFrom(a))
                {
                    expected[road.to] = Min(expected[road.to], expected[a] + road.time);
                }
            }
        }
        const ShortestPaths paths = Dijkstra(graph, starts);
        for (int i = 0; i < count; ++i)
        {
            CHECK(paths.time[i] == expected[i]);
            if (expected[i] == Unreachable) { continue; }
            // Adding up the roads on the route must give the same time.
            const DynArray<int> route = paths.RouteTo(i);
            int time = paths.time[route[0]];
            for (int s = 1; s < route.Num(); ++s) { time += graph.RoadTime(route[s - 1], route[s]); }
            CHECK(route.Last() == i && time == expected[i]);
        }
    }
}

TEST(MinimumCutMatchesTryingEverySet)
{
    SeededRandom random(21);
    int possible = 0, impossible = 0, largest = 0, undone = 0;
    for (int round = 0; round < 1500; ++round)
    {
        const int count = random.NextInt(3, 11);
        const Graph graph = RandomGraph(count, random.NextInt(count, 4 * count), random);
        const int robber = 0;
        DynArray<int> exits;
        for (int i = random.NextInt(1, 5); i > 0; --i)
        {
            const int exit = random.NextInt(1, count - 1);
            if (!Contains(exits, exit)) { exits.Add(exit); }
        }
        DynArray<bool> canBlock;
        const int percent = random.NextInt(50, 100);
        for (int i = 0; i < count; ++i) { canBlock.Add(random.NextInt(1, 100) <= percent); }

        int smallest = -1;
        for (int set = 0; set < (1 << count); ++set)
        {
            HashSet<int> blocked;
            bool allowed = !(set & 1);
            for (int i = 0; i < count; ++i)
            {
                if (set & (1 << i)) { blocked.Add(i); allowed = allowed && canBlock[i]; }
            }
            const int size = blocked.Num();
            if (allowed && (smallest == -1 || size < smallest) && !CanEscape(graph, robber, exits, blocked)) { smallest = size; }
        }

        const MinimumCut cut = FindMinimumCut(graph, robber, exits, canBlock);
        CHECK(cut.possible == (smallest != -1));
        if (!cut.possible)
        {
            ++impossible;
            // The last search is the proof: a whole route that nobody can block.
            const DynArray<FlowStep>& open = cut.searches.Last();
            bool isRoute = open[0].from == robber && Contains(exits, open.Last().to);
            for (int i = 0; i < open.Num(); ++i)
            {
                isRoute = isRoute && !open[i].undo && !canBlock[open[i].to] && graph.RoadTime(open[i].from, open[i].to) != -1
                    && (i == 0 || open[i - 1].to == open[i].from);
            }
            CHECK(isRoute);
            continue;
        }
        ++possible;
        largest = Max(largest, smallest);
        CHECK(cut.flow == smallest);
        CHECK(cut.searches.Num() == smallest);
        for (int i = 0; i <= cut.searches.Num(); ++i) { CHECK(FlowIsCorrect(cut, i, graph, robber, exits, canBlock)); }
        for (const DynArray<FlowStep>& search : cut.searches)
        {
            for (const FlowStep& step : search) { undone += step.undo; }
        }
        for (const DynArray<int>* side : {&cut.nearRobber, &cut.nearExits})
        {
            CHECK(side->Num() == smallest);
            bool allowed = true;
            for (const int i : *side) { allowed = allowed && canBlock[i] && i != robber; }
            CHECK(allowed);
            HashSet<int> sideBlocked;
            sideBlocked.AddAll(*side);
            CHECK(!CanEscape(graph, robber, exits, sideBlocked));
        }
    }
    CHECK(possible > 300 && impossible > 300 && largest >= 4 && undone > 0); // the test covers every case
}

TEST(HungarianMatchesTryingEveryAssignment)
{
    SeededRandom random(22);
    for (int round = 0; round < 1500; ++round)
    {
        const int rows = random.NextInt(1, 6);
        const int columns = random.NextInt(rows, 7);
        DynArray<DynArray<int>> cost;
        for (int r = 0; r < rows; ++r)
        {
            DynArray<int> line;
            for (int c = 0; c < columns; ++c)
            {
                line.Add(random.NextInt(1, 100) <= 25 ? NotAllowed : random.NextInt(0, 30));
            }
            cost.Add(line);
        }
        DynArray<bool> columnUsed;
        columnUsed.Resize(columns, false);
        long long best = LLONG_MAX;
        TryEveryAssignment(cost, 0, 0, columnUsed, best);

        const DynArray<int> result = AssignRowsToColumns(cost);
        long long total = 0;
        HashSet<int> used;
        for (int r = 0; r < rows; ++r) { total += cost[r][result[r]]; used.Add(result[r]); }
        CHECK(total == best);
        CHECK(used.Num() == rows);
    }
}
