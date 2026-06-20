#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/slope.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::delaunayConstrained;
using leadline::FaceSlope;
using leadline::faceSlope;
using leadline::faceSlopes;
using leadline::Point;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

// Один треугольник (0,0),(100,0),(50,80) с заданными глубинами; dABC = 8000.
TinField triTin(double d0, double d1, double d2)
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, d0}, Sounding{Point{100, 0}, d1}, Sounding{Point{50, 80}, d2}};
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

bool near(double a, double b, double tol) { return std::fabs(a - b) < tol; }

} // namespace

// Плоскость, падающая на восток: z = 10 + 0.1·x -> (10,20,15). dz/dx=0.1, dz/dy=0, aspect=90 (E).
LL_TEST(slope_east_falling_aspect_90)
{
  const FaceSlope s = faceSlope(triTin(10.0, 20.0, 15.0), 0);
  CHECK(near(s.dzdx, 0.1, 1e-12));
  CHECK(near(s.dzdy, 0.0, 1e-12));
  CHECK(near(s.aspect, 90.0, 1e-6));
  CHECK(near(s.slope, std::atan(0.1), 1e-12));
}

// Плоскость, падающая на север: z = 10 + 0.1·y -> (10,10,18). dz/dy=0.1, dz/dx=0, aspect=0 (N).
LL_TEST(slope_north_falling_aspect_0)
{
  const FaceSlope s = faceSlope(triTin(10.0, 10.0, 18.0), 0);
  CHECK(near(s.dzdy, 0.1, 1e-12));
  CHECK(near(s.dzdx, 0.0, 1e-12));
  CHECK(near(s.aspect, 0.0, 1e-6));
}

// Плоская грань (равные глубины) -> нет направления, aspect = -1, slope = 0.
LL_TEST(slope_flat_has_no_aspect)
{
  const FaceSlope s = faceSlope(triTin(12.0, 12.0, 12.0), 0);
  CHECK(s.aspect == -1.0);
  CHECK(s.slope == 0.0);
}

// faceSlopes покрывает все грани; детерминизм.
LL_TEST(slope_all_faces_and_determinism)
{
  const TinField tin = triTin(10.0, 20.0, 15.0);
  CHECK(faceSlopes(tin).size() == tin.ct.mesh.triangles.size());
  CHECK(faceSlope(tin, 0).aspect == faceSlope(tin, 0).aspect);
}

// Конвенция aspect строго [0,360). Крошечный отрицательный dz/dx (грань почти-на-север, чуть
// западнее) даёт угол ~−0° → +360 округлялся РОВНО в 360.0 (вне диапазона). Регрессия на wrap:
// dzdx=-1e-300, dzdy>0 → aspect обязан быть ~0 (север), не 360.
LL_TEST(slope_aspect_tiny_negative_x_wraps_to_zero)
{
  const FaceSlope s = faceSlope(triTin(0.0, -1e-298, 1.0), 0);
  CHECK(s.dzdx < 0.0);
  CHECK(s.aspect >= 0.0 && s.aspect < 360.0);
  CHECK(near(s.aspect, 0.0, 1e-6));
}
