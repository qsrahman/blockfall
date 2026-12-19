#pragma once

#include <iostream>
#include <type_traits>

namespace blockfall {
namespace test {

struct Counts {
    int run = 0;
    int failed = 0;

    void reset() {
        run = 0;
        failed = 0;
    }
};

inline Counts& counts() {
    static Counts instance;
    return instance;
}

template <typename T>
void printValue(std::ostream& os, const T& value) {
    if constexpr (std::is_enum<T>::value) {
        os << static_cast<std::underlying_type_t<T>>(value);
    } else {
        os << value;
    }
}

}  // namespace test
}  // namespace blockfall

#define BF_TEST(name)                                                        \
    do {                                                                     \
        auto& bf_counts = ::blockfall::test::counts();                       \
        ++bf_counts.run;                                                     \
        if (!(name)) {                                                       \
            ++bf_counts.failed;                                              \
            std::cerr << "FAIL [" << __func__ << "]: " << #name << " ("      \
                      << __FILE__ << ":" << __LINE__ << ")\n";               \
        }                                                                    \
    } while (false)

#define BF_TEST_EQ(expected, actual)                                         \
    do {                                                                     \
        auto& bf_counts = ::blockfall::test::counts();                       \
        ++bf_counts.run;                                                     \
        const auto& bf_expected = (expected);                                \
        const auto& bf_actual = (actual);                                    \
        if (!(bf_expected == bf_actual)) {                                   \
            ++bf_counts.failed;                                              \
            std::cerr << "FAIL [" << __func__ << "]: " << #expected          \
                      << " == " << #actual << " (";                          \
            ::blockfall::test::printValue(std::cerr, bf_expected);           \
            std::cerr << " vs ";                                             \
            ::blockfall::test::printValue(std::cerr, bf_actual);             \
            std::cerr << ") at " << __FILE__ << ":" << __LINE__ << "\n";     \
        }                                                                    \
    } while (false)
