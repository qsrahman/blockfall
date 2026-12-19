#pragma once

#include <iostream>

#define BF_TEST(name)                                                      \
    do {                                                                   \
        ++tests_run;                                                       \
        if (!(name)) {                                                     \
            ++tests_failed;                                                \
            std::cerr << "FAIL: " << #name << " (" << __FILE__ << ":"    \
                      << __LINE__ << ")\n";                               \
        }                                                                  \
    } while (false)
