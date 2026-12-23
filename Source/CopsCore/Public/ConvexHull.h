#pragma once

#include "CoreApi.h"
#include "DynArray.h"
#include "Geometry.h"

namespace cr
{
    // The corners of the tightest outline around the points, anticlockwise,
    // as point numbers (Andrew's monotone chain). Like a rubber band around
    // pins. O(n log n), because of the sorting.
    CR_API DynArray<int> ConvexHull(const DynArray<Point>& points);
}
