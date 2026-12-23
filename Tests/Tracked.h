#pragma once

// A value that counts how many copies of itself exist. If a container forgets
// to destroy an element, or destroys one twice, the count does not return to 0.
struct Tracked
{
    // One count per thread, because tests run at the same time on different threads.
    static inline thread_local int alive = 0;

    int value;
    int* heapCopy; // makes a double destroy or a use after destroy crash loudly

    Tracked(int v = 0) : value(v), heapCopy(new int(v)) { ++alive; }
    Tracked(const Tracked& other) : value(other.value), heapCopy(new int(*other.heapCopy)) { ++alive; }
    Tracked& operator=(const Tracked& other)
    {
        value = other.value;
        *heapCopy = *other.heapCopy;
        return *this;
    }
    ~Tracked() { delete heapCopy; heapCopy = nullptr; --alive; }

    bool operator<(const Tracked& other) const { return value < other.value; }
    bool operator==(const Tracked& other) const { return value == other.value; }
};
