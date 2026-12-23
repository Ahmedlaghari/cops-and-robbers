#pragma once

#include "CoreAssert.h"
#include "DynArray.h"
#include "Less.h"

#include <utility>

namespace cr
{
    // Priority queue: Pop always gives the smallest item.
    //
    // A complete binary tree stored in an array. The children of item i are
    // at 2i+1 and 2i+2, and no item is larger than its children, so the
    // smallest is always at index 0.
    //
    //   Top   O(1)
    //   Push  O(log n)
    //   Pop   O(log n)
    template <typename T, typename LessThan = Less>
    class BinaryHeap
    {
    public:
        explicit BinaryHeap(LessThan lessThan = LessThan()) : lessThan(std::move(lessThan)) {}

        int Num() const { return items.Num(); }
        bool IsEmpty() const { return items.IsEmpty(); }

        const T& Top() const
        {
            CR_ASSERT(!IsEmpty());
            return items[0];
        }

        void Push(T value)
        {
            items.Add(std::move(value));
            SiftUp(items.Num() - 1);
        }

        T Pop()
        {
            CR_ASSERT(!IsEmpty());
            T top = std::move(items[0]);
            items.RemoveAtSwap(0); // the last item becomes the root
            SiftDown(0);
            return top;
        }

        void Clear() { items.Clear(); }

    private:
        // Swaps an item with its parent until the parent is not larger.
        void SiftUp(int index)
        {
            while (index > 0)
            {
                const int parent = (index - 1) / 2;
                if (!lessThan(items[index], items[parent]))
                {
                    return;
                }
                std::swap(items[index], items[parent]);
                index = parent;
            }
        }

        // Swaps an item with its smaller child until neither child is smaller.
        void SiftDown(int index)
        {
            for (;;)
            {
                const int left = 2 * index + 1;
                const int right = left + 1;
                int smallest = index;
                if (left < items.Num() && lessThan(items[left], items[smallest]))
                {
                    smallest = left;
                }
                if (right < items.Num() && lessThan(items[right], items[smallest]))
                {
                    smallest = right;
                }
                if (smallest == index)
                {
                    return;
                }
                std::swap(items[index], items[smallest]);
                index = smallest;
            }
        }

        DynArray<T> items;
        LessThan lessThan;
    };
}
