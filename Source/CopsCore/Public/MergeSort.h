#pragma once

#include "DynArray.h"
#include "Less.h"

#include <utility>

namespace cr
{
    namespace detail
    {
        // Sorts items[begin] .. items[end - 1].
        template <typename T, typename LessThan>
        void MergeSortRange(DynArray<T>& items, DynArray<T>& scratch, int begin, int end, const LessThan& lessThan)
        {
            if (end - begin < 2)
            {
                return;
            }
            const int middle = begin + (end - begin) / 2;
            MergeSortRange(items, scratch, begin, middle, lessThan);
            MergeSortRange(items, scratch, middle, end, lessThan);

            // Merge the two sorted halves by repeatedly taking the smaller front.
            int left = begin;
            int right = middle;
            for (int out = begin; out < end; ++out)
            {
                // On a tie we take the left one, which keeps equal items in
                // their original order (a stable sort).
                const bool takeRight = left == middle || (right < end && lessThan(items[right], items[left]));
                scratch[out] = std::move(takeRight ? items[right++] : items[left++]);
            }
            for (int i = begin; i < end; ++i)
            {
                items[i] = std::move(scratch[i]);
            }
        }
    }

    // Merge sort. O(n log n) in every case, uses O(n) extra memory, stable.
    template <typename T, typename LessThan = Less>
    void MergeSort(DynArray<T>& items, const LessThan& lessThan = LessThan())
    {
        DynArray<T> scratch = items;
        detail::MergeSortRange(items, scratch, 0, items.Num(), lessThan);
    }
}
