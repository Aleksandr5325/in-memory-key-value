#pragma once

#include <cstddef>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

// Minimal self-contained test harness: no external frameworks.
namespace testfw {

inline int checks = 0;
inline int failures = 0;
inline int tests = 0;
inline int failed_tests = 0;

inline std::string repr(const std::string& value) {
    return "\"" + value + "\"";
}

inline std::string repr(const char* value) {
    return std::string("\"") + value + "\"";
}

inline std::string repr(bool value) {
    return value ? "true" : "false";
}

inline std::string repr(int value) {
    return std::to_string(value);
}

inline std::string repr(std::size_t value) {
    return std::to_string(value);
}

inline std::string repr(const std::optional<std::string>& value) {
    return value ? ("\"" + *value + "\"") : "(nil)";
}

inline std::string repr(const std::vector<std::string>& value) {
    std::string result = "[";
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i != 0) {
            result += ", ";
        }
        result += value[i];
    }
    result += "]";
    return result;
}

inline void check(bool condition, const std::string& message) {
    ++checks;
    if (!condition) {
        ++failures;
        std::cout << "  [FAIL] " << message << '\n';
    }
}

template <typename Actual, typename Expected>
void check_eq(const Actual& actual, const Expected& expected, const std::string& message) {
    ++checks;
    if (!(actual == expected)) {
        ++failures;
        std::cout << "  [FAIL] " << message << ": expected " << repr(expected)
                  << ", got " << repr(actual) << '\n';
    }
}

using TestFunction = void (*)();

inline bool test(const std::string& name, TestFunction function) {
    ++tests;
    std::cout << "[TEST] " << name << '\n';
    const int before = failures;
    function();
    const bool ok = (failures == before);
    if (!ok) {
        ++failed_tests;
    }
    std::cout << (ok ? "  [PASS]\n" : "  [FAILED]\n");
    return ok;
}

inline int report() {
    std::cout << '\n'
              << "Total: " << tests << " tests, " << checks << " checks, "
              << failures << " failures (" << failed_tests << " failed tests)\n";
    return failures == 0 ? 0 : 1;
}

} // namespace testfw
