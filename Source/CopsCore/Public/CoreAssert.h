#pragma once

#include <cstdio>
#include <cstdlib>

// Stops the program with a message if a rule is broken, such as reading past
// the end of an array. Always on, so mistakes show up early.
#define CR_ASSERT(Condition) \
    do { if (!(Condition)) { \
        std::fprintf(stderr, "%s:%d: CR_ASSERT(%s) failed\n", __FILE__, __LINE__, #Condition); \
        std::abort(); } } while (false)
