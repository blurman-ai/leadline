#include "profile/profiler.h"
#include "test_harness.h"

using leadline::profile::registry;
using leadline::profile::ScopedTimer;

// Реестр глобален и накапливается через весь прогон, поэтому ярлыки тут уникальны,
// а сам реестр НЕ сбрасываем (иначе затрём пер-тестовые замеры харнеса).

LL_TEST(profiler_counts_calls)
{
  for (int i = 0; i < 5; ++i)
  {
    ScopedTimer t("ll_selftest_loop");
  }
  REQUIRE(registry().count("ll_selftest_loop") == 1);
  CHECK(registry().at("ll_selftest_loop").calls == 5);
  CHECK(registry().at("ll_selftest_loop").inclNanos >= registry().at("ll_selftest_loop").selfNanos);
}

LL_TEST(profiler_excludes_child_time)
{
  {
    ScopedTimer parent("ll_selftest_parent");
    ScopedTimer child("ll_selftest_child");
  }
  REQUIRE(registry().count("ll_selftest_parent") == 1);
  REQUIRE(registry().count("ll_selftest_child") == 1);
  const auto &p = registry().at("ll_selftest_parent");
  const auto &c = registry().at("ll_selftest_child");
  // Родитель включает ребёнка: его inclusive не меньше inclusive ребёнка,
  // а его self (exclusive) не больше его же inclusive.
  CHECK(p.inclNanos >= c.inclNanos);
  CHECK(p.selfNanos <= p.inclNanos);
}
