#pragma once

#include "CoreAssert.h"

#include <cstddef>
#include <new>
#include <utility>

namespace cr
{
    // Array that grows when it is full.
    //
    // Elements sit next to each other in one block of memory. When the block
    // is full we move everything into a block twice the size.
    //
    //   operator[]    O(1)
    //   Add           O(1) amortised (O(n) on the rare call that grows)
    //   RemoveLast    O(1)
    //   RemoveAtSwap  O(1), but changes the order
    template <typename T>
    class DynArray
    {
        static_assert(alignof(T) <= alignof(std::max_align_t), "over-aligned types are not supported");

    public:
        DynArray() = default;

        DynArray(const DynArray& other)
        {
            Reserve(other.count);
            for (int i = 0; i < other.count; ++i)
            {
                Add(other.items[i]);
            }
        }

        DynArray(DynArray&& other) noexcept { SwapWith(other); }

        // Takes a copy (or a moved-in temporary) and swaps with it, so this
        // handles copy assignment, move assignment and self-assignment.
        DynArray& operator=(DynArray other) noexcept
        {
            SwapWith(other);
            return *this;
        }

        ~DynArray()
        {
            Clear();
            ::operator delete(items);
        }

        int Num() const { return count; }
        bool IsEmpty() const { return count == 0; }

        T& operator[](int index)
        {
            CR_ASSERT(index >= 0 && index < count);
            return items[index];
        }
        const T& operator[](int index) const
        {
            CR_ASSERT(index >= 0 && index < count);
            return items[index];
        }

        T& Last() { return (*this)[count - 1]; }
        const T& Last() const { return (*this)[count - 1]; }

        // "value" is a separate copy, so array.Add(array[0]) is safe even
        // when adding makes the array move to new memory.
        void Add(T value)
        {
            if (count == capacity)
            {
                Reserve(capacity == 0 ? 8 : capacity * 2);
            }
            new (items + count) T(std::move(value));
            ++count;
        }

        void RemoveLast()
        {
            CR_ASSERT(count > 0);
            --count;
            items[count].~T();
        }

        // Fills the hole with the last element instead of shifting the rest.
        void RemoveAtSwap(int index)
        {
            CR_ASSERT(index >= 0 && index < count);
            if (index != count - 1)
            {
                items[index] = std::move(items[count - 1]);
            }
            RemoveLast();
        }

        // Shrinks, or grows by adding copies of "fill".
        void Resize(int newCount, T fill = T())
        {
            CR_ASSERT(newCount >= 0);
            Reserve(newCount);
            while (count > newCount)
            {
                RemoveLast();
            }
            while (count < newCount)
            {
                Add(fill);
            }
        }

        // Makes room for at least newCapacity elements. Never shrinks.
        void Reserve(int newCapacity)
        {
            if (newCapacity <= capacity)
            {
                return;
            }
            T* newItems = static_cast<T*>(::operator new(static_cast<std::size_t>(newCapacity) * sizeof(T)));
            for (int i = 0; i < count; ++i)
            {
                new (newItems + i) T(std::move(items[i]));
                items[i].~T();
            }
            ::operator delete(items);
            items = newItems;
            capacity = newCapacity;
        }

        // Removes every element but keeps the memory for reuse.
        void Clear()
        {
            while (count > 0)
            {
                RemoveLast();
            }
        }

        // Lets "for (const T& x : array)" work.
        T* begin() { return items; }
        T* end() { return items + count; }
        const T* begin() const { return items; }
        const T* end() const { return items + count; }

    private:
        void SwapWith(DynArray& other) noexcept
        {
            std::swap(items, other.items);
            std::swap(count, other.count);
            std::swap(capacity, other.capacity);
        }

        T* items = nullptr;
        int count = 0;
        int capacity = 0;
    };
}
