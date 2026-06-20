#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::contourLevel;
using leadline::delaunayConstrained;
using leadline::IsoLevel;
using leadline::Point;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

// Один треугольник с заданными угловыми глубинами: узлы (0,0),(100,0),(50,80) в порядке ввода.
TinField triTin(double d0, double d1, double d2)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, d0}, Sounding{Point{100, 0}, d1}, Sounding{Point{50, 80}, d2}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

bool finiteSeg(const leadline::IsoSeg &s)
{
  return std::isfinite(s.ax) && std::isfinite(s.ay) && std::isfinite(s.bx) && std::isfinite(s.by);
}

} // namespace

// Конкретный ручной кейс: глубины {10,20,10}, L=15 -> отрезок по серединам straddling-рёбер.
LL_TEST(contour_single_triangle_midpoints)
{
  const TinField tin = triTin(10.0, 20.0, 10.0);
  const IsoLevel lv = contourLevel(tin, 15.0);
  REQUIRE(lv.segs.size() == 1);
  const leadline::IsoSeg &s = lv.segs[0];
  CHECK(s.ax == 50.0 && s.ay == 0.0);  // середина ребра (0,0)-(100,0): 10->20
  CHECK(s.bx == 75.0 && s.by == 40.0); // середина ребра (100,0)-(50,80): 20->10
  CHECK(finiteSeg(s));
}

// Уровень вне диапазона глубин грани -> пусто.
LL_TEST(contour_no_crossing_outside_range)
{
  const TinField tin = triTin(10.0, 20.0, 10.0);
  CHECK(contourLevel(tin, 25.0).segs.empty()); // глубже всех углов
  CHECK(contourLevel(tin, 5.0).segs.empty());  // мельче всех углов
}

// Уровень ровно на единственной "верхней" вершине -> нулевой отрезок отброшен (0 сегментов).
LL_TEST(contour_vertex_on_level_drops_zero_length)
{
  const TinField tin = triTin(15.0, 10.0, 10.0); // вершина 0 == L, остальные ниже
  CHECK(contourLevel(tin, 15.0).segs.empty());
}

// Уровень на вершине, но изолиния реальна (вершина-конец отрезка) -> один валидный сегмент.
LL_TEST(contour_vertex_on_level_valid_segment)
{
  const TinField tin = triTin(10.0, 20.0, 15.0); // вершина 2 == L, между ниже и выше
  const IsoLevel lv = contourLevel(tin, 15.0);
  REQUIRE(lv.segs.size() == 1);
  CHECK(finiteSeg(lv.segs[0]));
}
