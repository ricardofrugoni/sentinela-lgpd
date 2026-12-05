#pragma once

#include <iostream>
#include <vector>

namespace mini_test {

struct TestCase {
    const char* name;
    void (*fn)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

}  // namespace mini_test

#define TEST_CASE(name)                                                 \
    static void name();                                                 \
    static const ::mini_test::Registrar name##_registrar{#name, &name}; \
    static void name()

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            ++::mini_test::failures();                                              \
            std::cerr << __FILE__ << ':' << __LINE__ << ": falhou: " #expr << '\n'; \
        }                                                                           \
    } while (false)

#define CHECK_EQ(actual, expected)                                                                 \
    do {                                                                                           \
        const auto& actual_ = (actual);                                                            \
        const auto& expected_ = (expected);                                                        \
        if (!(actual_ == expected_)) {                                                             \
            ++::mini_test::failures();                                                             \
            std::cerr << __FILE__ << ':' << __LINE__ << ": falhou: " #actual " == " #expected "\n" \
                      << "    obtido:   " << actual_ << "\n    esperado: " << expected_ << '\n';   \
        }                                                                                          \
    } while (false)

#define CHECK_THROWS(expr)                                                                       \
    do {                                                                                         \
        bool threw_ = false;                                                                     \
        try {                                                                                    \
            (void)(expr);                                                                        \
        } catch (...) {                                                                          \
            threw_ = true;                                                                       \
        }                                                                                        \
        if (!threw_) {                                                                           \
            ++::mini_test::failures();                                                           \
            std::cerr << __FILE__ << ':' << __LINE__ << ": deveria lançar exceção: " #expr "\n"; \
        }                                                                                        \
    } while (false)
