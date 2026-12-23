#pragma once

#include "CoreApi.h"
#include "DynArray.h"

namespace cr
{
    // Use this cost for a pair that must not be matched. The result avoids
    // these whenever it can, so check the result for any that are left.
    constexpr int NotAllowed = 1000000000;

    // Hungarian algorithm: gives each row its own column so that the total
    // cost is as small as possible. cost[row][column]; there must be at least
    // as many columns as rows. Returns the column for each row.
    // O(rows^2 * columns).
    CR_API DynArray<int> AssignRowsToColumns(const DynArray<DynArray<int>>& cost);
}
