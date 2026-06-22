#include <cstdio>
#include <vector>

#include "cdt.h"
#include "geomorph/sliver.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

// Известная щепка → один Steiner в середине длинного ребра; нормальный треугольник → ничего.
LL_TEST(sliver_steiner_finds_thin_triangle)
{
  Triangulation thin;
  thin.vertices = {{0, 0}, {1000, 0}, {500, 20}}; // основание 1000, высота 20 → мин. угол ~2°
  thin.triangles = {{0, 1, 2}};
  const std::vector<Point> st = sliverSteiner(thin, 10.0);
  REQUIRE(st.size() == 1);
  CHECK(st[0].x == 500 && st[0].y == 0); // середина длинного ребра (0,0)-(1000,0)

  Triangulation fat;
  fat.vertices = {{0, 0}, {1000, 0}, {500, 866}}; // ~равносторонний → не щепка
  fat.triangles = {{0, 1, 2}};
  CHECK(sliverSteiner(fat, 10.0).empty());
}

// Замер на реальном дне: щепки есть, кандидаты считаются, детерминизм.
LL_TEST(sliver_steiner_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<Point> st = sliverSteiner(mesh.tin.ct.mesh, 10.0);
  std::fprintf(stderr, "  sliver-Steiner на дне: граней=%zu кандидатов=%zu\n", mesh.tin.ct.mesh.triangles.size(),
               st.size());
  CHECK(!st.empty()); // щепки есть → кандидаты есть
  CHECK(sliverSteiner(mesh.tin.ct.mesh, 10.0).size() == st.size()); // детерминизм
}
