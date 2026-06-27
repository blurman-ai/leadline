#pragma once

// Lightweight scoped profiler: RAII guard sets label in constructor, in destructor adds duration to single
// registry (total time + call count), report() prints summary "how much % of total time does each label consume".
//
// Measures wall-clock -> by definition NON-deterministic. Therefore: measurement and stderr print only;
// NEVER affects pipeline output (TIN/metrics/contours). Instrumentation enabled by LL_PROFILE flag;
// without it macros are no-op (zero-cost). Reference source (RAII + aggregate + % of total): ctrack, MIT,
// https://github.com/Compaile/ctrack—see DECISIONS.md / THIRD_PARTY.md.
//
// Self-time (exclusive): nested scope time subtracted from parent, so exclusive sum over all labels =
// wall-clock of outer scopes = exactly 100%.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace leadline::profile
{

struct Entry
{
  std::int64_t selfNanos = 0; // time excluding children
  std::int64_t inclNanos = 0; // full time including children
  std::int64_t calls = 0;
};

inline std::map<std::string, Entry> &registry()
{
  static std::map<std::string, Entry> r;
  return r;
}

// Stack of active frames: pointers to "child time" counter of each live scope.
inline std::vector<std::int64_t *> &activeStack()
{
  static thread_local std::vector<std::int64_t *> s;
  return s;
}

class ScopedTimer
{
public:
  explicit ScopedTimer(std::string label) : label_(std::move(label)), start_(std::chrono::steady_clock::now())
  {
    activeStack().push_back(&childNanos_);
  }

  ~ScopedTimer()
  {
    const auto end = std::chrono::steady_clock::now();
    const std::int64_t total = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start_).count();
    activeStack().pop_back();
    if (!activeStack().empty())
    {
      *activeStack().back() += total; // all our time is "child time" for parent
    }
    Entry &e = registry()[label_];
    e.selfNanos += total - childNanos_;
    e.inclNanos += total;
    e.calls += 1;
  }

  ScopedTimer(const ScopedTimer &) = delete;
  ScopedTimer &operator=(const ScopedTimer &) = delete;

private:
  std::string label_;
  std::chrono::steady_clock::time_point start_;
  std::int64_t childNanos_ = 0;
};

inline void reset() { registry().clear(); }

// Prints table sorted by descending self-time, with % of total self.
inline void report(std::FILE *out = stderr)
{
  std::int64_t grand = 0;
  std::vector<std::pair<std::string, Entry>> rows(registry().begin(), registry().end());
  for (const auto &[name, e] : rows)
  {
    grand += e.selfNanos;
  }
  std::sort(rows.begin(), rows.end(),
            [](const auto &a, const auto &b) { return a.second.selfNanos > b.second.selfNanos; });

  std::fprintf(out, "\n=== leadline profile (self time) ===\n");
  std::fprintf(out, "%10s %7s %8s %10s  %s\n", "self_ms", "%", "calls", "incl_ms", "label");
  const double denom = grand > 0 ? static_cast<double>(grand) : 1.0;
  for (const auto &[name, e] : rows)
  {
    std::fprintf(out, "%10.2f %6.1f%% %8lld %10.2f  %s\n", e.selfNanos / 1e6, 100.0 * e.selfNanos / denom,
                 static_cast<long long>(e.calls), e.inclNanos / 1e6, name.c_str());
  }
  std::fprintf(out, "total self %.2f ms across %zu label(s)\n", grand / 1e6, rows.size());
}

} // namespace leadline::profile

#define LL_PROFILE_CONCAT_(a, b) a##b
#define LL_PROFILE_CONCAT(a, b) LL_PROFILE_CONCAT_(a, b)

#ifdef LL_PROFILE
#define LL_PROFILE_SCOPE(label) ::leadline::profile::ScopedTimer LL_PROFILE_CONCAT(ll_prof_, __LINE__)(label)
#define LL_PROFILE_FUNC() LL_PROFILE_SCOPE(__func__)
#define LL_PROFILE_REPORT() ::leadline::profile::report()
#else
#define LL_PROFILE_SCOPE(label) ((void)0)
#define LL_PROFILE_FUNC() ((void)0)
#define LL_PROFILE_REPORT() ((void)0)
#endif
