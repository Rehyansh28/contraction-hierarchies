// Simple test utilities used by all test files.
// Provides pass/fail checks, exception checks, and a final failure summary.
// No external framework or macros; non-zero exit code indicates a failed test.

#ifndef CH_TEST_HELPERS_HPP
#define CH_TEST_HELPERS_HPP

#include <exception>
#include <functional>
#include <iostream>
#include <string>

namespace test {

// Number of failed checks so far in this executable.
inline int& failure_count() {
    static int failures = 0;
    return failures;
}

inline int& check_count() {
    static int checks = 0;
    return checks;
}

inline void check(bool condition, const std::string& description) {
    check_count()++;
    if (condition) {
        std::cout << "  [PASS] " << description << "\n";
    } else {
        std::cout << "  [FAIL] " << description << "\n";
        failure_count()++;
    }
}

inline void check_equal(long long actual, long long expected, const std::string& description) {
    check_count()++;
    if (actual == expected) {
        std::cout << "  [PASS] " << description << " (= " << expected << ")\n";
    } else {
        std::cout << "  [FAIL] " << description << ": expected " << expected << " but got "
                  << actual << "\n";
        failure_count()++;
    }
}

// Runs `code` and passes if it throws a std::exception (any subclass).
inline void check_throws(const std::function<void()>& code, const std::string& description) {
    check_count()++;
    try {
        code();
    } catch (const std::exception& error) {
        std::cout << "  [PASS] " << description << " (threw: " << error.what() << ")\n";
        return;
    } catch (...) {
        std::cout << "  [FAIL] " << description << ": threw something that is not a std::exception\n";
        failure_count()++;
        return;
    }
    std::cout << "  [FAIL] " << description << ": nothing was thrown\n";
    failure_count()++;
}

inline void section(const std::string& name) {
    std::cout << "\n" << name << "\n";
}

// Prints a summary and returns the process exit code.
inline int finish(const std::string& suite_name) {
    std::cout << "\n" << suite_name << ": " << (check_count() - failure_count()) << " / "
              << check_count() << " checks passed\n";
    return failure_count() == 0 ? 0 : 1;
}

}  // namespace test

#endif  // CH_TEST_HELPERS_HPP
