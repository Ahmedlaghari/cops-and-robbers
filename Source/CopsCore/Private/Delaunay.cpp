#include "Delaunay.h"

#include "HashTable.h"

namespace cr
{
    DynArray<Triangle> DelaunayTriangles(const DynArray<Point>& points)
    {
        const int count = points.Num();

        // Start with one huge triangle around the whole map. Its corners get
        // the numbers after the real points, and are removed at the end.
        // They are far enough away that no short road is lost by removing
        // them, and close enough that InsideCircle cannot overflow.
        DynArray<Point> all = points;
        all.Add({-MapSize, -MapSize});
        all.Add({14000, -MapSize});
        all.Add({-MapSize, 14000});

        DynArray<Triangle> triangles;
        triangles.Add({count, count + 1, count + 2});

        DynArray<Edge> edges; // edges of the triangles removed for one point
        for (int p = 0; p < count; ++p)
        {
            // 1. Remove every triangle whose circle contains the new point.
            edges.Clear();
            for (int t = triangles.Num() - 1; t >= 0; --t)
            {
                const Triangle triangle = triangles[t];
                if (InsideCircle(all[triangle.a], all[triangle.b], all[triangle.c], all[p]))
                {
                    edges.Add({triangle.a, triangle.b});
                    edges.Add({triangle.b, triangle.c});
                    edges.Add({triangle.c, triangle.a});
                    triangles.RemoveAtSwap(t);
                }
            }

            // 2. The removed triangles leave a hole. An edge inside the hole
            //    was in two removed triangles, once in each direction. The
            //    outline of the hole is made of the edges seen only once.
            for (int i = 0; i < edges.Num(); ++i)
            {
                bool shared = false;
                for (int j = 0; j < edges.Num() && !shared; ++j)
                {
                    shared = edges[i].a == edges[j].b && edges[i].b == edges[j].a;
                }
                // 3. Fill the hole by joining its outline to the new point.
                if (!shared)
                {
                    triangles.Add({edges[i].a, edges[i].b, p});
                }
            }
        }

        DynArray<Triangle> result;
        for (const Triangle& triangle : triangles)
        {
            if (triangle.a < count && triangle.b < count && triangle.c < count)
            {
                result.Add(triangle);
            }
        }
        return result;
    }

    DynArray<Edge> UniqueEdges(const DynArray<Triangle>& triangles)
    {
        DynArray<Edge> edges;
        HashTable<std::uint64_t, bool> seen;
        const auto add = [&](int a, int b)
        {
            const Edge edge = a < b ? Edge{a, b} : Edge{b, a};
            bool& alreadySeen = seen.FindOrAdd((static_cast<std::uint64_t>(edge.a) << 32) | static_cast<std::uint32_t>(edge.b));
            if (!alreadySeen)
            {
                alreadySeen = true;
                edges.Add(edge);
            }
        };
        for (const Triangle& triangle : triangles)
        {
            add(triangle.a, triangle.b);
            add(triangle.b, triangle.c);
            add(triangle.c, triangle.a);
        }
        return edges;
    }
}
