#pragma once

#include "CoreApi.h"
#include "Delaunay.h"
#include "Graph.h"

#include <cstdint>

namespace cr
{
    struct CitySettings
    {
        std::uint64_t seed = 1;
        int intersections = 200;   // approximate
        int exits = 8;
        int cops = 6;
        int extraRoadPercent = 40; // how many of the roads left out of the spanning tree are added back
    };

    struct City
    {
        DynArray<Point> positions; // of each intersection
        DynArray<Edge> roads;
        Graph graph;               // the same roads, for the algorithms
        DynArray<int> outline;     // convex hull, anticlockwise
        int spacing = 0;           // smallest distance between intersections

        int bank = 0;              // where the robber starts
        DynArray<int> exits;
        DynArray<int> copStarts;
    };

    // Builds a city. The same settings always give the same city.
    CR_API City GenerateCity(const CitySettings& settings);
}
