#pragma once
#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace sl_test {

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

struct Failure {
    std::string msg;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> r;
    return r;
}

inline int register_test(const std::string& name, std::function<void()> fn) {
    registry().push_back({name, std::move(fn)});
    return 0;
}

inline int run_all() {
    const auto& tests = registry();
    const size_t total = tests.size();
    size_t passed = 0, failed = 0;
    std::printf("=== SwitchLink Automated Test Suite (%zu tests) ===\n", total);
    for (size_t i = 0; i < total; ++i) {
        try {
            tests[i].fn();
            ++passed;
            std::printf("\033[1;32m[OK]\033[0m TEST %zu/%zu - %s\n", i + 1, total, tests[i].name.c_str());
        } catch (const Failure& f) {
            ++failed;
            std::printf("\033[1;31m[FAILED]\033[0m TEST %zu/%zu - %s (%s)\n", i + 1, total, tests[i].name.c_str(), f.msg.c_str());
        } catch (const std::exception& e) {
            ++failed;
            std::printf("\033[1;31m[FAILED]\033[0m TEST %zu/%zu - %s (exception: %s)\n", i + 1, total, tests[i].name.c_str(), e.what());
        }
    }
    std::printf("=== Summary: %zu/%zu passed, %zu failed ===\n", passed, total, failed);
    return failed == 0 ? 0 : 1;
}

} // namespace sl_test

#define SL_CAT2(a, b) a##b
#define SL_CAT(a, b) SL_CAT2(a, b)
#define SL_TEST(name) \
    static void SL_CAT(sl_test_fn_, __LINE__)(); \
    static int SL_CAT(sl_test_reg_, __LINE__) = ::sl_test::register_test(name, SL_CAT(sl_test_fn_, __LINE__)); \
    static void SL_CAT(sl_test_fn_, __LINE__)()

#define SL_EXPECT(cond) do { \
    if (!(cond)) throw ::sl_test::Failure(std::string("line ") + std::to_string(__LINE__) + ": " #cond); \
} while (0)

#define SL_EXPECT_EQ(a, b) do { \
    const auto _a = (a); const auto _b = (b); \
    if (!(_a == _b)) { \
        std::ostringstream _oss; \
        _oss << "line " << __LINE__ << ": " #a " (" << _a << ") != " #b " (" << _b << ")"; \
        throw ::sl_test::Failure(_oss.str()); \
    } \
} while (0)
