#include "PoissonDisk.h"

#include "SpatialGrid.h"

#include <cmath>

namespace cr
{
    namespace
    {
        constexpr int Radius = MapSize / 2;
        constexpr Point Centre{Radius, Radius};

        // How many times we try to place a neighbour before giving up on a point.
        constexpr int Attempts = 30;

        // A position between 1 and 2 spacings away from "from". Picks from a
        // square and retries until it lands in the ring, so no sin or cos is
        // needed and every computer gets exactly the same answer.
        Point RandomInRing(Point from, int spacing, SeededRandom& random)
        {
            const std::int64_t inner = static_cast<std::int64_t>(spacing) * spacing;
            for (;;)
            {
                // Two separate lines: C++ does not fix the order in which
                // function arguments are worked out.
                const int dx = random.NextInt(-2 * spacing, 2 * spacing);
                const int dy = random.NextInt(-2 * spacing, 2 * spacing);
                const std::int64_t distance = DistanceSquared({dx, dy}, {0, 0});
                if (distance >= inner && distance <= 4 * inner)
                {
                    return {from.x + dx, from.y + dy};
                }
            }
        }
    }

    DynArray<Point> PoissonDisk(int spacing, SeededRandom& random)
    {
        CR_ASSERT(spacing > 0);
        DynArray<Point> points;
        DynArray<int> active; // points that may still have room around them
        SpatialGrid grid(spacing);

        const auto place = [&](Point point)
        {
            grid.Add(point, points.Num());
            active.Add(points.Num());
            points.Add(point);
        };

        place(Centre);
        while (!active.IsEmpty())
        {
            const int pick = random.NextInt(0, active.Num() - 1);
            const Point from = points[active[pick]];
            bool placed = false;
            for (int attempt = 0; attempt < Attempts && !placed; ++attempt)
            {
                const Point candidate = RandomInRing(from, spacing, random);
                if (DistanceSquared(candidate, Centre) <= static_cast<std::int64_t>(Radius) * Radius
                    && !grid.HasPointWithin(candidate, spacing))
                {
                    place(candidate);
                    placed = true;
                }
            }
            if (!placed)
            {
                active.RemoveAtSwap(pick);
            }
        }
        return points;
    }

    int SpacingForCount(int wantedPoints)
    {
        CR_ASSERT(wantedPoints > 0);
        // Random points at least s apart end up using about s*s / 0.7 of area each.
        const double area = 3.14159265358979 * Radius * Radius;
        const int spacing = static_cast<int>(std::sqrt(0.7 * area / wantedPoints));
        return spacing > 1 ? spacing : 1;
    }
}
