#include "SpanningTree.h"

#include "MergeSort.h"
#include "UnionFind.h"

namespace cr
{
    SpanningTreeResult MinimumSpanningTree(const DynArray<Point>& points, const DynArray<Edge>& edges)
    {
        struct Candidate
        {
            std::int64_t length; // squared, which sorts the same and stays exact
            Edge edge;
        };
        DynArray<Candidate> candidates;
        candidates.Reserve(edges.Num());
        for (const Edge& edge : edges)
        {
            candidates.Add({DistanceSquared(points[edge.a], points[edge.b]), edge});
        }
        MergeSort(candidates, [](const Candidate& a, const Candidate& b) { return a.length < b.length; });

        SpanningTreeResult result;
        UnionFind groups(points.Num());
        for (const Candidate& candidate : candidates)
        {
            const Edge edge = candidate.edge;
            (groups.Union(edge.a, edge.b) ? result.tree : result.unused).Add(edge);
        }
        return result;
    }
}
