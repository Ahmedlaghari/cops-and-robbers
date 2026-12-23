#pragma once

namespace cr
{
    // Default ordering for sorting and heaps: uses the type's own "<".
    struct Less
    {
        template <typename T>
        bool operator()(const T& a, const T& b) const { return a < b; }
    };
}
