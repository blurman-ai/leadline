#pragma once

// Лёгкий scoped-профайлер: RAII-гард ставит метку в конструкторе, в деструкторе
// добавляет длительность в единый реестр (суммарное время + число вызовов), а
// report() печатает сводку «сколько % от общего времени ест каждый ярлык».
//
// Меряет wall-clock -> по определению НЕдетерминирован. Поэтому: только замер и
// печать в stderr; НИКОГДА не влияет на вывод пайплайна (TIN/метрики/контуры).
// Инструментация включается флагом LL_PROFILE; без него макросы — no-op (zero-cost).
// Источник-референс (RAII + агрегат + % от total): ctrack, MIT,
// https://github.com/Compaile/ctrack — см. DECISIONS.md / THIRD_PARTY.md.
//
// Self-time (exclusive): время вложенных scope вычитается из родителя, поэтому
// сумма exclusive по всем ярлыкам = wall-clock внешних scope = ровно 100%.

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
  std::int64_t selfNanos = 0; // время за вычетом детей
  std::int64_t inclNanos = 0; // полное время вместе с детьми
  std::int64_t calls = 0;
};

inline std::map<std::string, Entry> &registry()
{
  static std::map<std::string, Entry> r;
  return r;
}

// Стек активных кадров: указатели на счётчик «времени детей» каждого живого scope.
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
      *activeStack().back() += total; // всё наше время — это «время детей» для родителя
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

// Печатает таблицу, отсортированную по убыванию self-времени, с % от общего self.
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
