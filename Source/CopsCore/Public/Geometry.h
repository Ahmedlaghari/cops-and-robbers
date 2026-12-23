#pragma once

#include <cstdint>

namespace cr
{
    // Map positions are whole numbers from 0 to MapSize. That keeps every
    // calculation below exact in 64 bits: there are no rounding errors, so
    // "is this point left of that line?" is never answered wrongly.
    constexpr int MapSize = 4096;

    struct Point
    {
        int x = 0;
        int y = 0;
        bool operator==(const Point& other) const { return x == other.x && y == other.y; }
    };

    inline std::int64_t DistanceSquared(Point a, Point b)
    {
        const std::int64_t dx = a.x - b.x;
        const std::int64_t dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    // Positive if going a -> b -> c turns left, negative if it turns right,
    // zero if the three points are on one line.
    inline std::int64_t Turn(Point a, Point b, Point c)
    {
        return static_cast<std::int64_t>(b.x - a.x) * (c.y - a.y)
             - static_cast<std::int64_t>(b.y - a.y) * (c.x - a.x);
    }

    // True if p is strictly inside the circle through a, b and c.
    // a, b, c must be in anticlockwise order.
    inline bool InsideCircle(Point a, Point b, Point c, Point p)
    {
        const std::int64_t ax = a.x - p.x, ay = a.y - p.y;
        const std::int64_t bx = b.x - p.x, by = b.y - p.y;
        const std::int64_t cx = c.x - p.x, cy = c.y - p.y;
        const std::int64_t a2 = ax * ax + ay * ay;
        const std::int64_t b2 = bx * bx + by * by;
        const std::int64_t c2 = cx * cx + cy * cy;
        return a2 * (bx * cy - by * cx) - b2 * (ax * cy - ay * cx) + c2 * (ax * by - ay * bx) > 0;
    }
}
