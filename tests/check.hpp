#pragma once

#include <cstdio>
#include <iostream>

inline int g_failures = 0;

#define CHECK(condition)                                                                   \
    do {                                                                                   \
        if (!(condition)) {                                                                \
            ++g_failures;                                                                  \
            std::cerr << __FILE__ << ':' << __LINE__ << ": failed: " << #condition << '\n'; \
        }                                                                                  \
    } while (false)

inline int report(const char* suite) {
    std::cout << suite << (g_failures == 0 ? ": ok\n" : ": FAILED\n");
    return g_failures == 0 ? 0 : 1;
}
