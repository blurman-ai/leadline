#pragma once

// Minimal header-only test harness: test registry + macros CHECK/REQUIRE + runAll().
// Zero external dependency, offline, deterministic (see DECISIONS.md 2026-06-19).

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "profile/profiler.h" // per-test measurement under LL_PROFILE flag (else no-op)

namespace lltest
{

struct TestCase
{
  std::string name;
  std::function<void()> fn;
};

inline std::vector<TestCase> &registry()
{
  static std::vector<TestCase> r;
  return r;
}

inline int &failCount()
{
  static int c = 0;
  return c;
}

struct Registrar
{
  Registrar(const std::string &name, std::function<void()> fn) { registry().push_back(TestCase{name, std::move(fn)}); }
};

inline void reportFailure(const char *file, int line, const char *expr)
{
  ++failCount();
  std::printf("    FAIL %s:%d  %s\n", file, line, expr);
}

// Runs one case, prints its result line and returns whether it passed.
inline bool runCase(const TestCase &tc)
{
  const int before = failCount();
  {
    LL_PROFILE_SCOPE(tc.name);
    tc.fn();
  }
  const bool ok = failCount() == before;
  std::printf(ok ? "[  OK  ] %s\n" : "[ FAIL ] %s\n", tc.name.c_str());
  return ok;
}

inline int runAll()
{
  int failedTests = 0;
  for (const TestCase &tc : registry())
  {
    failedTests += runCase(tc) ? 0 : 1;
  }
  std::printf("\n%zu test(s), %d failed, %d check failure(s)\n", registry().size(), failedTests, failCount());
  LL_PROFILE_REPORT();
  return (failedTests == 0) ? 0 : 1;
}

} // namespace lltest

#define LL_TEST(name)                                                                                                  \
  static void name();                                                                                                  \
  static ::lltest::Registrar ll_registrar_##name(#name, name);                                                         \
  static void name()

#define CHECK(expr)                                                                                                    \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!(expr))                                                                                                       \
    {                                                                                                                  \
      ::lltest::reportFailure(__FILE__, __LINE__, #expr);                                                              \
    }                                                                                                                  \
  } while (false)

#define REQUIRE(expr)                                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!(expr))                                                                                                       \
    {                                                                                                                  \
      ::lltest::reportFailure(__FILE__, __LINE__, #expr);                                                              \
      return;                                                                                                          \
    }                                                                                                                  \
  } while (false)
