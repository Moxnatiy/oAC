#pragma once

// A minimal check macro: prints the failing expression and counts failures.

#include <cstdio>

inline int g_failures = 0;

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                         #expr);                                                    \
            ++g_failures;                                                           \
        }                                                                           \
    } while (0)

#define CHECK_RESULT() (g_failures == 0 ? 0 : 1)
