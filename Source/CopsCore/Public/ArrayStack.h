#pragma once

#include "DynArray.h"

#include <utility>

namespace cr
{
    // Last in, first out. The top of the stack is the end of the array, so
    // nothing ever has to shift. Push is O(1) amortised, Pop and Top are O(1).
    template <typename T>
    class ArrayStack
    {
    public:
        int Num() const { return items.Num(); }
        bool IsEmpty() const { return items.IsEmpty(); }

        void Push(T value) { items.Add(std::move(value)); }

        T Pop()
        {
            T top = std::move(items.Last());
            items.RemoveLast();
            return top;
        }

        const T& Top() const { return items.Last(); }

    private:
        DynArray<T> items;
    };
}
