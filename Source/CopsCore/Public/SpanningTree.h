#pragma once

#include "CoreApi.h"
#include "Delaunay.h"

namespace cr
{
    struct SpanningTreeResult
    {
        DynArray<Edge> tree;   // the cheapest edges that connect everything
        DynArray<Edge> unused; // the rest, shortest first
    };

    // Minimum spanning tree (Kruskal): go through the edges from shortest to
    // longest and keep each one that joins two separate groups.
    // O(E log E), because of the sorting.
    CR_API SpanningTreeResult MinimumSpanningTree(const DynArray<Point>& points, const DynArray<Edge>& edges);
}
