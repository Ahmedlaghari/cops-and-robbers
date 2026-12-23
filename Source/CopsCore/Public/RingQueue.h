#pragma once

#include "CoreAssert.h"
#include "DynArray.h"

#include <utility>

namespace cr
{
    // First in, first out. The array is used as a circle: when the back
    // reaches the end it wraps to the start, reusing slots freed by Pop.
    // Push is O(1) amortised, Pop and Front are O(1).
    // T needs a default constructor, because unused slots hold T().
    template <typename T>
    class RingQueue
    {
    public:
        int Num() const { return count; }
        bool IsEmpty() const { return count == 0; }

        void Push(T value)
        {
            if (count == slots.Num())
            {
                Grow();
            }
            slots[(front + count) % slots.Num()] = std::move(value);
            ++count;
        }

        T Pop()
        {
            CR_ASSERT(count > 0);
            T value = std::move(slots[front]);
            slots[front] = T(); // release anything the old value was holding
            front = (front + 1) % slots.Num();
            --count;
            return value;
        }

        const T& Front() const
        {
            CR_ASSERT(count > 0);
            return slots[front];
        }

    private:
        // Doubles the circle and unrolls it, so the front is at slot 0 again.
        void Grow()
        {
            DynArray<T> bigger;
            bigger.Resize(count == 0 ? 8 : count * 2);
            for (int i = 0; i < count; ++i)
            {
                bigger[i] = std::move(slots[(front + i) % slots.Num()]);
            }
            slots = std::move(bigger);
            front = 0;
        }

        DynArray<T> slots;
        int front = 0;
        int count = 0;
    };
}
