#ifndef HOMM3_TESTS_CHECK_H
#define HOMM3_TESTS_CHECK_H

#include "fixed_ints.h"

#include <stdio.h>

#include <string>

inline i32 g_failures = 0;

inline void check(bool passed, const std::string& what)
{
    if (!passed) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

template <class Value, class Expected>
void checkEqual(const Value& value, const Expected& expected, const std::string& what)
{
    check(value == expected, what);
}

inline int verdict(const char* what)
{
    if (g_failures) {
        fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    printf("%s checks passed\n", what);
    return 0;
}

#endif
