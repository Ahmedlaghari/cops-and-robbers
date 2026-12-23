#pragma once

#include "CoreApi.h"
#include "DynArray.h"
#include "Geometry.h"
#include "HashTable.h"

namespace cr
{
    // Spatial hash: the map is divided into square cells, and a hash table
    // stores which points are in each cell. To find what is near a position we
    // look only at the cells around it, not at every point.
    class SpatialGrid
    {
    public:
        CR_API explicit SpatialGrid(int cellSize);

        CR_API void Add(Point position, int id);

        // True if any point is closer than "distance", which may be at most
        // the cell size. O(1) on average when points are spread out.
        CR_API bool HasPointWithin(Point position, int distance) const;

        // The id of the nearest point, or -1 if there is none within maxDistance.
        CR_API int FindNearest(Point position, int maxDistance) const;

    private:
        struct Cell
        {
            int x;
            int y;
            bool operator==(const Cell& other) const { return x == other.x && y == other.y; }
        };
        struct CellHash
        {
            std::uint64_t operator()(const Cell& cell) const
            {
                // Pack both numbers into one 64-bit value, then scramble it.
                return MixBits((static_cast<std::uint64_t>(static_cast<std::uint32_t>(cell.x)) << 32)
                             | static_cast<std::uint32_t>(cell.y));
            }
        };
        struct Entry
        {
            Point position;
            int id;
        };

        Cell CellOf(Point position) const;

        int cellSize;
        HashTable<Cell, DynArray<Entry>, CellHash> cells;
    };
}
