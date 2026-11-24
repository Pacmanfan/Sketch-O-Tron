// Sketch-O-Tron — minimal test framework (no external dependency).
//   TEST(suite_case_name) { CHECK(...); CHECK_EQ(a, b); REQUIRE(...); }
// The runner (test_main.cpp) prints one PASS/FAIL line per case, accepts
// name filters as arguments, and writes a JUnit report to $PROJECT_TEST_JUNIT
// for scripts/run_tests.py.
#pragma once
#include <cmath>
#include <sstream>
#include <string>

namespace sot_test {

struct Case {
    const char* name;
    const char* file;
    void (*fn)();
    Case* next;
};

struct Registrar {
    Registrar(const char* name, const char* file, void (*fn)());
};

void fail(const char* file, int line, const std::string& message);
bool currentFailed();

template <typename A, typename B>
std::string describe(const char* ea, const char* eb, const A& a, const B& b) {
    std::ostringstream os;
    os << ea << " == " << eb << "  (" << a << " vs " << b << ")";
    return os.str();
}

}  // namespace sot_test

#define TEST(name)                                                         \
    static void name();                                                    \
    static sot_test::Registrar sot_reg_##name(#name, __FILE__, &name);     \
    static void name()

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) sot_test::fail(__FILE__, __LINE__, "CHECK(" #cond ")"); \
    } while (0)

#define REQUIRE(cond)                                                      \
    do {                                                                   \
        if (!(cond)) {                                                     \
            sot_test::fail(__FILE__, __LINE__, "REQUIRE(" #cond ")");      \
            return;                                                        \
        }                                                                  \
    } while (0)

#define CHECK_EQ(a, b)                                                     \
    do {                                                                   \
        auto&& sot_a = (a);                                                \
        auto&& sot_b = (b);                                                \
        if (!(sot_a == sot_b)) sot_test::fail(__FILE__, __LINE__, sot_test::describe(#a, #b, sot_a, sot_b)); \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                              \
    do {                                                                   \
        double sot_a = (a), sot_b = (b);                                   \
        if (!(std::fabs(sot_a - sot_b) <= (eps))) sot_test::fail(__FILE__, __LINE__, sot_test::describe(#a, #b, sot_a, sot_b)); \
    } while (0)

// Status helpers: print the message of an unexpected failure.
#define CHECK_OK(expr)                                                     \
    do {                                                                   \
        sot::Status sot_st = (expr);                                       \
        if (!sot_st.ok()) sot_test::fail(__FILE__, __LINE__, std::string(#expr " failed: ") + sot_st.message); \
    } while (0)

#define REQUIRE_OK(expr)                                                   \
    do {                                                                   \
        sot::Status sot_st = (expr);                                       \
        if (!sot_st.ok()) {                                                \
            sot_test::fail(__FILE__, __LINE__, std::string(#expr " failed: ") + sot_st.message); \
            return;                                                        \
        }                                                                  \
    } while (0)

#define CHECK_CODE(expr, expected)                                         \
    do {                                                                   \
        sot::Status sot_st = (expr);                                       \
        if (sot_st.code != (expected))                                     \
            sot_test::fail(__FILE__, __LINE__, std::string(#expr " returned '") + sot::errorCodeName(sot_st.code) + "' (" + sot_st.message + "), expected '" + sot::errorCodeName(expected) + "'"); \
    } while (0)
