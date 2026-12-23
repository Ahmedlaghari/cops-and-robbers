#include "SpatialGrid.h"

namespace cr
{
    SpatialGrid::SpatialGrid(int cellSize) : cellSize(cellSize)
    {
        CR_ASSERT(cellSize > 0);
    }

    SpatialGrid::Cell SpatialGrid::CellOf(Point position) const
    {
        // Round down, also for negative numbers (C++ division rounds to 0).
        const auto divideDown = [this](int value)
        {
            return value >= 0 ? value / cellSize : -((-value + cellSize - 1) / cellSize);
        };
        return {divideDown(position.x), divideDown(position.y)};
    }

    void SpatialGrid::Add(Point position, int id)
    {
        cells.FindOrAdd(CellOf(position)).Add({position, id});
    }

    bool SpatialGrid::HasPointWithin(Point position, int distance) const
    {
        CR_ASSERT(distance <= cellSize);
        const Cell centre = CellOf(position);
        const std::int64_t limit = static_cast<std::int64_t>(distance) * distance;
        for (int y = centre.y - 1; y <= centre.y + 1; ++y)
        {
            for (int x = centre.x - 1; x <= centre.x + 1; ++x)
            {
                if (const DynArray<Entry>* entries = cells.Find({x, y}))
                {
                    for (const Entry& entry : *entries)
                    {
                        if (DistanceSquared(entry.position, position) < limit)
                        {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    int SpatialGrid::FindNearest(Point position, int maxDistance) const
    {
        const Cell low = CellOf({position.x - maxDistance, position.y - maxDistance});
        const Cell high = CellOf({position.x + maxDistance, position.y + maxDistance});
        std::int64_t best = static_cast<std::int64_t>(maxDistance) * maxDistance + 1;
        int bestId = -1;
        for (int y = low.y; y <= high.y; ++y)
        {
            for (int x = low.x; x <= high.x; ++x)
            {
                if (const DynArray<Entry>* entries = cells.Find({x, y}))
                {
                    for (const Entry& entry : *entries)
                    {
                        const std::int64_t distance = DistanceSquared(entry.position, position);
                        if (distance < best)
                        {
                            best = distance;
                            bestId = entry.id;
                        }
                    }
                }
            }
        }
        return bestId;
    }
}
