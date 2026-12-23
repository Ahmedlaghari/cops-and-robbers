#pragma once

// A very small test framework.
//   TEST(Name) { CHECK(condition); }
// Tests register themselves; TestMain.cpp runs them all, several at once on
// different processor cores. Tests share nothing, so that is safe. Each test
// keeps its own failures and messages, and they are printed in order at the end.

#include "TextBuffer.h"

#include <cstdarg>
#include <cstdio>

namespace test
{
    struct Case
    {
        const char* name;
        void (*run)();
        Case* next;
    };

    inline Case*& First() { static Case* first = nullptr; return first; }

    // For the test running on this thread.
    inline int& Failures() { thread_local int failures = 0; return failures; }
    inline cr::TextBuffer& Output() { thread_local cr::TextBuffer output; return output; }

    // Like printf, but kept with the test's other messages.
    inline void Print(const char* format, ...)
    {
        char line[1024];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(line, sizeof(line), format, arguments);
        va_end(arguments);
        Output() += line;
    }

    struct Register
    {
        Case entry;
        Register(const char* name, void (*run)()) : entry{name, run, First()} { First() = &entry; }
    };
}

#define TEST(Name) \
    static void Test_##Name(); \
    static test::Register Register_##Name(#Name, &Test_##Name); \
    static void Test_##Name()

#define CHECK(Condition) \
    do { if (!(Condition)) { ++test::Failures(); \
        test::Print("    %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #Condition); } } while (false)
