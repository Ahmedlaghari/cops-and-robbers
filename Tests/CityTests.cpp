// The city generator, checked against slow but obviously correct versions.

#include "City.h"
#include "ArrayStack.h"
#include "ConvexHull.h"
#include "HashSet.h"
#include "MergeSort.h"
#include "PoissonDisk.h"
#include "SpanningTree.h"
#include "SpatialGrid.h"
#include "TestFramework.h"
#include "TestHelpers.h"

#include <cstdint>

using namespace cr;
using test::Min;
using test::SameItems;

namespace
{
    DynArray<Point> RandomPoints(int count, int size, SeededRandom& random)
    {
        HashSet<std::uint64_t> used; // x and y packed into one number
        DynArray<Point> points;
        while (points.Num() < count)
        {
            const int x = random.NextInt(0, size);
            const int y = random.NextInt(0, size);
            const std::uint64_t key = (static_cast<std::uint64_t>(x) << 32) | static_cast<std::uint32_t>(y);
            if (used.Add(key)) { points.Add({x, y}); }
        }
        return points;
    }

    bool RoadsCross(Point a, Point b, Point c, Point d)
    {
        if (a == c || a == d || b == c || b == d) { return false; }
        const auto sign = [](std::int64_t v) { return v > 0 ? 1 : v < 0 ? -1 : 0; };
        const int abc = sign(Turn(a, b, c)), abd = sign(Turn(a, b, d));
        const int cda = sign(Turn(c, d, a)), cdb = sign(Turn(c, d, b));
        return abc * abd <= 0 && cda * cdb <= 0 && (abc || abd || cda || cdb);
    }

    int CountCrossings(const DynArray<Point>& points, const DynArray<Edge>& edges)
    {
        int crossings = 0;
        for (int i = 0; i < edges.Num(); ++i)
        {
            for (int j = i + 1; j < edges.Num(); ++j)
            {
                crossings += RoadsCross(points[edges[i].a], points[edges[i].b], points[edges[j].a], points[edges[j].b]);
            }
        }
        return crossings;
    }

    // Prim's algorithm on every pair of points: a different method from the
    // one being tested, and it does not rely on the Delaunay triangulation.
    DynArray<std::int64_t> PrimEdgeLengths(const DynArray<Point>& points)
    {
        DynArray<std::int64_t> best, used;
        best.Resize(points.Num(), INT64_MAX);
        DynArray<bool> done;
        done.Resize(points.Num(), false);
        best[0] = 0;
        for (int step = 0; step < points.Num(); ++step)
        {
            int next = -1;
            for (int i = 0; i < points.Num(); ++i)
            {
                if (!done[i] && (next < 0 || best[i] < best[next])) { next = i; }
            }
            done[next] = true;
            if (step > 0) { used.Add(best[next]); }
            for (int i = 0; i < points.Num(); ++i)
            {
                if (!done[i]) { best[i] = Min(best[i], DistanceSquared(points[i], points[next])); }
            }
        }
        MergeSort(used);
        return used;
    }
}

TEST(SpatialGridMatchesCheckingEveryPoint)
{
    SeededRandom random(10);
    const DynArray<Point> points = RandomPoints(300, MapSize, random);
    SpatialGrid grid(150);
    for (int i = 0; i < points.Num(); ++i) { grid.Add(points[i], i); }

    for (int query = 0; query < 3000; ++query)
    {
        const Point q{random.NextInt(-300, MapSize + 300), random.NextInt(-300, MapSize + 300)};
        const int distance = random.NextInt(1, 150);
        std::int64_t nearest = INT64_MAX;
        for (const Point& p : points) { nearest = Min(nearest, DistanceSquared(p, q)); }
        CHECK(grid.HasPointWithin(q, distance) == (nearest < static_cast<std::int64_t>(distance) * distance));

        const int range = random.NextInt(1, 700);
        const int found = grid.FindNearest(q, range);
        CHECK((found >= 0) == (nearest <= static_cast<std::int64_t>(range) * range));
        CHECK(found < 0 || DistanceSquared(points[found], q) == nearest);
    }
}

TEST(PoissonPointsKeepTheirDistance)
{
    for (int seed = 0; seed < 20; ++seed)
    {
        SeededRandom random(seed);
        const int spacing = SpacingForCount(300);
        const DynArray<Point> points = PoissonDisk(spacing, random);
        CHECK(points.Num() > 240 && points.Num() < 360);
        bool apart = true;
        for (int i = 0; i < points.Num(); ++i)
        {
            for (int j = i + 1; j < points.Num(); ++j)
            {
                apart = apart && DistanceSquared(points[i], points[j]) >= static_cast<std::int64_t>(spacing) * spacing;
            }
        }
        CHECK(apart);
    }
}

TEST(DelaunayCirclesAreEmpty)
{
    for (int seed = 0; seed < 60; ++seed)
    {
        SeededRandom random(seed);
        // Small maps force many points onto shared lines and circles, which
        // is what breaks triangulations that use rounded numbers.
        const int size = seed % 3 == 0 ? 12 : seed % 3 == 1 ? 60 : MapSize;
        const DynArray<Point> points = RandomPoints(80, size, random);
        const DynArray<Triangle> triangles = DelaunayTriangles(points);
        CHECK(triangles.Num() > 80); // about two triangles per point
        bool empty = true, anticlockwise = true;
        for (const Triangle& t : triangles)
        {
            anticlockwise = anticlockwise && Turn(points[t.a], points[t.b], points[t.c]) > 0;
            for (const Point& p : points)
            {
                empty = empty && !InsideCircle(points[t.a], points[t.b], points[t.c], p);
            }
        }
        CHECK(empty);
        CHECK(anticlockwise);
        CHECK(CountCrossings(points, UniqueEdges(triangles)) == 0);
    }
}

TEST(SpanningTreeMatchesPrim)
{
    for (int seed = 0; seed < 60; ++seed)
    {
        SeededRandom random(seed + 100);
        const DynArray<Point> points = RandomPoints(120, seed % 2 ? 40 : MapSize, random);
        const SpanningTreeResult result = MinimumSpanningTree(points, UniqueEdges(DelaunayTriangles(points)));
        DynArray<std::int64_t> ours;
        for (const Edge& edge : result.tree) { ours.Add(DistanceSquared(points[edge.a], points[edge.b])); }
        MergeSort(ours);
        CHECK(SameItems(ours, PrimEdgeLengths(points)));
    }
}

TEST(ConvexHullContainsEverything)
{
    for (int seed = 0; seed < 100; ++seed)
    {
        SeededRandom random(seed + 200);
        const DynArray<Point> points = RandomPoints(60, seed % 2 ? 9 : MapSize, random);
        const DynArray<int> hull = ConvexHull(points);
        CHECK(hull.Num() >= 3);
        for (int i = 0; i < hull.Num(); ++i)
        {
            const Point a = points[hull[i]];
            const Point b = points[hull[(i + 1) % hull.Num()]];
            const Point c = points[hull[(i + 2) % hull.Num()]];
            CHECK(Turn(a, b, c) > 0); // a real corner, not a point on a side
            for (const Point& p : points) { CHECK(Turn(a, b, p) >= 0); }
        }
    }
}

TEST(CitiesAreConnectedWithoutCrossingsAndRepeatable)
{
    for (int seed = 0; seed < 40; ++seed)
    {
        CitySettings settings;
        settings.seed = seed;
        const City city = GenerateCity(settings);
        const int count = city.positions.Num();

        DynArray<bool> reached;
        reached.Resize(count, false);
        ArrayStack<int> todo;
        todo.Push(city.bank);
        reached[city.bank] = true;
        int reachedCount = 1;
        while (!todo.IsEmpty())
        {
            const int at = todo.Pop();
            for (const Road& road : city.graph.RoadsFrom(at))
            {
                if (!reached[road.to]) { reached[road.to] = true; ++reachedCount; todo.Push(road.to); }
            }
        }
        CHECK(reachedCount == count);
        CHECK(CountCrossings(city.positions, city.roads) == 0);

        CHECK(city.exits.Num() == settings.exits && city.copStarts.Num() == settings.cops);
        HashSet<int> exits;
        exits.AddAll(city.exits);
        CHECK(exits.Num() == settings.exits && !exits.Contains(city.bank));

        const City again = GenerateCity(settings);
        bool same = again.positions.Num() == count && again.roads.Num() == city.roads.Num();
        for (int i = 0; same && i < count; ++i) { same = again.positions[i] == city.positions[i]; }
        for (int i = 0; same && i < city.roads.Num(); ++i)
        {
            same = again.roads[i].a == city.roads[i].a && again.roads[i].b == city.roads[i].b;
        }
        for (int i = 0; same && i < settings.exits; ++i) { same = again.exits[i] == city.exits[i]; }
        for (int i = 0; same && i < settings.cops; ++i) { same = again.copStarts[i] == city.copStarts[i]; }
        CHECK(same);
    }
}
