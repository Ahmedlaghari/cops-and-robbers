#pragma once

#include "CoreApi.h"
#include "DynArray.h"
#include "Geometry.h"
#include "SeededRandom.h"

namespace cr
{
    // Fills a circle in the middle of the map with random points that are all
    // at least "spacing" apart (Bridson's algorithm). O(n) on average.
    // The first point is always the middle of the map.
    CR_API DynArray<Point> PoissonDisk(int spacing, SeededRandom& random);

    // The spacing that gives roughly this many points.
    CR_API int SpacingForCount(int wantedPoints);
}
