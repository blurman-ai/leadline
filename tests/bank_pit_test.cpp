#include <cstdio>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
// Мини-TIN: плоский треугольник ABC (z=5) + сосед ABD с апексом D глубже (z=7) → банка.
TinField flatFixture(double dDepth)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 1000}, {500, -1000}};
  t.triangles = {{0, 1, 2}, {1, 0, 3}}; // ABC и BAD делят ребро AB
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {5.0, 5.0, 5.0, dDepth});
}
} // namespace

// Ручная фикстура: плоская грань в ГЛУБОКОМ окружении → банка; в МЕЛКОМ → яма (вход→выход).
LL_TEST(bank_pit_classifies_flat_fixture)
{
  const TinField bankTin = flatFixture(7.0); // окружение глубже → банка
  const std::vector<FlatFeature> bank = detectFlatFeatures(bankTin, buildDcel(bankTin.ct));
  REQUIRE(bank.size() == 1);
  CHECK(bank[0].face == 0);
  CHECK(bank[0].level == 5.0);
  CHECK(bank[0].isBank); // окружение (D=7) глубже уровня (5) → банка
  CHECK(bank[0].amp > 1.99 && bank[0].amp < 2.01);

  const TinField pitTin = flatFixture(3.0); // окружение мельче → яма
  const std::vector<FlatFeature> pit = detectFlatFeatures(pitTin, buildDcel(pitTin.ct));
  REQUIRE(pit.size() == 1);
  CHECK(!pit[0].isBank); // окружение (D=3) мельче уровня (5) → яма
}

// Замер на реальном дне + детерминизм. Печать — отчёт (есть ли плоские грани на фикстуре).
LL_TEST(bank_pit_on_seabed_deterministic)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<FlatFeature> a = detectFlatFeatures(mesh.tin, mesh.dcel);
  const std::vector<FlatFeature> b = detectFlatFeatures(mesh.tin, mesh.dcel);
  int banks = 0;
  int pits = 0;
  for (const FlatFeature &f : a)
  {
    (f.isBank ? banks : pits)++;
  }
  std::fprintf(stderr, "  bank/pit (плоские грани на дне): всего=%zu  банки=%d  ямы=%d\n", a.size(), banks, pits);
  CHECK(a.size() == b.size()); // детерминизм
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].face == b[i].face && a[i].isBank == b[i].isBank);
  }
}
