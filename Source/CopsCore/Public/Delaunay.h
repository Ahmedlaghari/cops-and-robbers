#pragma once

#include "CoreApi.h"
#include "DynArray.h"
#include "Geometry.h"

namespace cr
{
    struct Triangle
    {
        int a, b, c; // point numbers, anticlockwise
    };

    struct Edge
    {
        int a, b; // point numbers, a < b
    };

    // Delaunay triangulation (Bowyer-Watson): joins nearby points into
    // triangles so that no circle through a triangle's corners contains
    // another point. This avoids long thin triangles, and no edges cross.
    //
    // Adds points one at a time and checks every triangle for each, so it is
    // O(n^2). That is fast enough for the few thousand points we need.
    // All points must be different and inside the map.
    CR_API DynArray<Triangle> DelaunayTriangles(const DynArray<Point>& points);

    // Every edge of the triangles, once each.
    CR_API DynArray<Edge> UniqueEdges(const DynArray<Triangle>& triangles);
}
