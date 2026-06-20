#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/anisotropy.h"
#include "geomorph/slope.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using leadline::buildDcel;
using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::DirectionField;
using leadline::faceSlopes;
using leadline::Point;
using leadline::solve2x2;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;
using leadline::vertexDirections;

namespace
{

bool near(double a, double b, double tol) { return std::fabs(a - b) < tol; }

constexpr double kPiHalf = 1.5707963267948966;

// 3×3 сетка соундингов с глубиной z = 10 + 0.1·x -> каждая грань имеет градиент (0.1, 0).
TinField linearInX()
{
  SparseChart c;
  for (int j = 0; j < 3; ++j)
  {
    for (int i = 0; i < 3; ++i)
    {
      c.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + 0.1 * (i * 100)});
    }
  }
  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return buildTinField(ct, in.depth);
}

} // namespace

// Замкнутый 2×2-eigensolve на известных матрицах.
LL_TEST(anisotropy_solve2x2_known)
{
  const DirectionField xx = solve2x2(1.0, 0.0, 0.0); // вдоль x
  CHECK(near(xx.theta, 0.0, 1e-12));
  CHECK(near(xx.coherence, 1.0, 1e-12));

  const DirectionField iso = solve2x2(1.0, 0.0, 1.0); // изотропно
  CHECK(near(iso.coherence, 0.0, 1e-12));

  const DirectionField yy = solve2x2(0.0, 0.0, 1.0); // вдоль y
  CHECK(near(yy.theta, kPiHalf, 1e-9));
  CHECK(near(yy.coherence, 1.0, 1e-12));
}

// Линейное поле z=10+0.1x: каждая грань — градиент (0.1,0) -> coherence=1, theta=0 во всех вершинах.
LL_TEST(anisotropy_linear_field_is_coherent)
{
  const TinField tin = linearInX();
  const Dcel d = buildDcel(tin.ct);
  const std::vector<DirectionField> dirs = vertexDirections(tin, d, faceSlopes(tin));
  REQUIRE(dirs.size() == tin.ct.mesh.vertices.size());
  for (const DirectionField &df : dirs)
  {
    CHECK(near(df.coherence, 1.0, 1e-9)); // единое направление везде
    CHECK(near(df.theta, 0.0, 1e-9));     // вдоль x
  }
}

// Детерминизм.
LL_TEST(anisotropy_is_deterministic)
{
  const TinField tin = linearInX();
  const Dcel d = buildDcel(tin.ct);
  const std::vector<DirectionField> a = vertexDirections(tin, d, faceSlopes(tin));
  const std::vector<DirectionField> b = vertexDirections(tin, d, faceSlopes(tin));
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].theta == b[i].theta);
    CHECK(a[i].coherence == b[i].coherence);
  }
}
