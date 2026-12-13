// GENESIS test support: a minimal assertion framework.
//
// Each test binary registers its cases through GENESIS_TEST and runs them
// through GENESIS_TEST_MAIN. A failed assertion records a message and the
// case continues, so one run reports every failure. Floating point
// comparisons use the documented tolerance policy of GENESIS section 7.4,
// and each call site justifies its tolerance values.
//
// Deviation record, following IC23 section 17: the assertions are macro
// based functions, which IC23 section 2.1 restricts. The rule identifier
// is IC23 2.1; the justification is that assertions require the file, the
// line, and the stringized condition of their call site, which only the
// preprocessor can capture; the alternatives, function templates, cannot
// provide them; the scope is limited to the test assertions of this
// header; and the deviation is re evaluated together with the harness
// decision of ADR-012, which this framework implements.

#ifndef GENESIS_TEST_SUPPORT_TEST_FRAMEWORK_HPP
#define GENESIS_TEST_SUPPORT_TEST_FRAMEWORK_HPP

#include <cmath>
#include <cstdio>
#include <vector>

namespace genesis::test {

struct TestCase {
    const char* suite;
    const char* name;
    void (*function)();
};

[[nodiscard]] inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

[[nodiscard]] inline int& failure_count() {
    static int count = 0;
    return count;
}

[[nodiscard]] inline const char*& current_case() {
    static const char* name = "";
    return name;
}

struct Registrar {
    Registrar(const char* suite, const char* name, void (*function)()) {
        registry().push_back(TestCase{suite, name, function});
    }
};

/// Runs every registered case and returns the process exit code.
[[nodiscard]] inline int run_all(const char* binary_name) {
    std::size_t failed_cases = 0;
    for (const TestCase& test_case : registry()) {
        current_case() = test_case.name;
        const int before = failure_count();
        std::printf("[ RUN  ] %s.%s\n", test_case.suite, test_case.name);
        test_case.function();
        // The failure counter is a global the assertion macros raise; the
        // analyzer models a single call path and cannot see that.
        // cppcheck-suppress knownConditionTrueFalse
        if (failure_count() > before) {
            ++failed_cases;
            std::printf("[ FAIL ] %s.%s\n", test_case.suite, test_case.name);
        } else {
            std::printf("[  OK  ] %s.%s\n", test_case.suite, test_case.name);
        }
    }
    std::printf("%zu of %zu cases failed in %s.\n", failed_cases, registry().size(), binary_name);
    return failed_cases == 0 ? 0 : 1;
}

} // namespace genesis::test

#define GENESIS_TEST(suite, name)                                                                  \
    static void suite##_##name();                                                                  \
    static const genesis::test::Registrar registrar_##suite##_##name{#suite, #name,                \
                                                                     &suite##_##name};             \
    static void suite##_##name()

#define GENESIS_TEST_MAIN()                                                                        \
    int main() {                                                                                   \
        return genesis::test::run_all("test binary");                                              \
    }

#define GENESIS_FAIL(message)                                                                      \
    do {                                                                                           \
        ++genesis::test::failure_count();                                                          \
        std::printf("  failure at %s:%d in %s: %s\n", __FILE__, __LINE__,                          \
                    genesis::test::current_case(), message);                                       \
    } while (false)

#define GENESIS_CHECK(condition)                                                                   \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++genesis::test::failure_count();                                                      \
            std::printf("  failure at %s:%d in %s: expected '%s'\n", __FILE__, __LINE__,           \
                        genesis::test::current_case(), #condition);                                \
        }                                                                                          \
    } while (false)

/// Compares value with reference under the GENESIS section 7.4 policy:
/// |value - reference| <= atol + rtol * |reference|.
#define GENESIS_CHECK_NEAR(value, reference, atol, rtol)                                           \
    do {                                                                                           \
        const double genesis_value = static_cast<double>(value);                                   \
        const double genesis_reference = static_cast<double>(reference);                           \
        const double genesis_atol = static_cast<double>(atol);                                     \
        const double genesis_rtol = static_cast<double>(rtol);                                     \
        const double genesis_difference = std::abs(genesis_value - genesis_reference);             \
        if (!(genesis_difference <= genesis_atol + genesis_rtol * std::abs(genesis_reference))) {  \
            ++genesis::test::failure_count();                                                      \
            std::printf("  failure at %s:%d in %s: %.17g differs from %.17g by %.3g\n", __FILE__,  \
                        __LINE__, genesis::test::current_case(), genesis_value, genesis_reference, \
                        genesis_difference);                                                       \
        }                                                                                          \
    } while (false)

#endif // GENESIS_TEST_SUPPORT_TEST_FRAMEWORK_HPP
