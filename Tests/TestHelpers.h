#pragma once

// Small helpers for the brute-force checks in the tests, so they can use our
// own DynArray instead of std::vector and <algorithm>.

#include "DynArray.h"

namespace test
{
    template <typename T>
    T Min(T a, T b) { return b < a ? b : a; }

    template <typename T>
    T Max(T a, T b) { return a < b ? b : a; }

    // Linear search: true if any item equals "value".
    template <typename T>
    bool Contains(const cr::DynArray<T>& items, const T& value)
    {
        for (const T& item : items)
        {
            if (item == value)
            {
                return true;
            }
        }
        return false;
    }

    // Same length and the same item at every position.
    template <typename T>
    bool SameItems(const cr::DynArray<T>& a, const cr::DynArray<T>& b)
    {
        if (a.Num() != b.Num())
        {
            return false;
        }
        for (int i = 0; i < a.Num(); ++i)
        {
            if (!(a[i] == b[i]))
            {
                return false;
            }
        }
        return true;
    }
}
