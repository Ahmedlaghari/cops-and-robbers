#include "City.h"

#include "ConvexHull.h"
#include "PoissonDisk.h"
#include "SpanningTree.h"

#include <cmath>

namespace cr
{
    namespace
    {
        // Chooses outline corners that are well spread out: start anywhere,
        // then keep taking the corner farthest from all the exits so far.
        DynArray<int> ChooseExits(const City& city, int wanted, SeededRandom& random)
        {
            DynArray<int> exits;
            DynArray<int> left = city.outline;
            int next = random.NextInt(0, left.Num() - 1);
            while (exits.Num() < wanted && !left.IsEmpty())
            {
                exits.Add(left[next]);
                left.RemoveAtSwap(next);
                std::int64_t farthest = -1;
                for (int i = 0; i < left.Num(); ++i)
                {
                    std::int64_t nearestExit = INT64_MAX;
                    for (const int exit : exits)
                    {
                        const std::int64_t distance = DistanceSquared(city.positions[left[i]], city.positions[exit]);
                        nearestExit = distance < nearestExit ? distance : nearestExit;
                    }
                    if (nearestExit > farthest)
                    {
                        farthest = nearestExit;
                        next = i;
                    }
                }
            }
            return exits;
        }

        // Random different intersections, none of them close to the bank.
        DynArray<int> ChooseCopStarts(const City& city, int wanted, SeededRandom& random)
        {
            constexpr std::int64_t MinDistance = MapSize / 5;
            DynArray<int> allowed;
            for (int i = 0; i < city.positions.Num(); ++i)
            {
                if (DistanceSquared(city.positions[i], city.positions[city.bank]) >= MinDistance * MinDistance)
                {
                    allowed.Add(i);
                }
            }
            DynArray<int> starts;
            while (starts.Num() < wanted && !allowed.IsEmpty())
            {
                const int pick = random.NextInt(0, allowed.Num() - 1);
                starts.Add(allowed[pick]);
                allowed.RemoveAtSwap(pick);
            }
            return starts;
        }
    }

    City GenerateCity(const CitySettings& settings)
    {
        SeededRandom random(settings.seed);
        City city;

        // 1. Intersections. The first point is the middle of the map: the bank.
        city.spacing = SpacingForCount(settings.intersections);
        city.positions = PoissonDisk(city.spacing, random);
        city.bank = 0;

        // 2. Possible roads, then the cheapest set that connects everything.
        const DynArray<Edge> possible = UniqueEdges(DelaunayTriangles(city.positions));
        SpanningTreeResult spanning = MinimumSpanningTree(city.positions, possible);
        city.roads = std::move(spanning.tree);

        // 3. A spanning tree has exactly one route between any two places, so
        //    add some roads back to make loops. Skip the long ones at the rim.
        const std::int64_t longest = 4ll * city.spacing * city.spacing;
        for (const Edge& edge : spanning.unused)
        {
            if (DistanceSquared(city.positions[edge.a], city.positions[edge.b]) <= longest
                && random.NextInt(1, 100) <= settings.extraRoadPercent)
            {
                city.roads.Add(edge);
            }
        }

        city.graph = Graph(city.positions.Num());
        for (const Edge& road : city.roads)
        {
            const double length = std::sqrt(static_cast<double>(DistanceSquared(city.positions[road.a], city.positions[road.b])));
            city.graph.AddRoad(road.a, road.b, static_cast<int>(length + 0.5));
        }

        // 4. Exits on the edge of the city, and the police.
        city.outline = ConvexHull(city.positions);
        city.exits = ChooseExits(city, settings.exits, random);
        city.copStarts = ChooseCopStarts(city, settings.cops, random);
        return city;
    }
}
