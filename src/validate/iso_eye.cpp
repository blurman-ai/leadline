#include "validate/iso_eye.h"

#include <cmath>
#include <cstddef>
#include <utility>

#include "cdt.h"
#include "contour_generalize.h"
#include "interpolate/sample.h"
#include "stage4_sampler.h"
#include "tin_build.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

double polylineLengthM(const std::vector<Point> &poly, double scaleX, double scaleY)
{
  double lenM = 0.0;
  for (std::size_t i = 0; i + 1 < poly.size(); ++i)
  {
    const double dx = static_cast<double>(poly[i + 1].x - poly[i].x);
    const double dy = static_cast<double>(poly[i + 1].y - poly[i].y);
    lenM += scaleX == scaleY ? std::hypot(dx, dy) / scaleX : std::hypot(dx / scaleX, dy / scaleY);
  }
  return lenM;
}

// Turn census of one stitched polyline: total absolute turn, vertex count and the #198 spike
// population (|turn| > 50 deg).
struct TurnAccumulator
{
  double turnSum = 0.0;
  int turnN = 0;
  int sharp50 = 0;
};

void accumulateTurns(const std::vector<Point> &poly, double scaleX, double scaleY, TurnAccumulator &acc)
{
  for (std::size_t i = 1; i + 1 < poly.size(); ++i)
  {
    const double dx1 = static_cast<double>(poly[i].x - poly[i - 1].x);
    const double dy1 = static_cast<double>(poly[i].y - poly[i - 1].y);
    const double dx2 = static_cast<double>(poly[i + 1].x - poly[i].x);
    const double dy2 = static_cast<double>(poly[i + 1].y - poly[i].y);
    const double a1 = scaleX == scaleY ? std::atan2(dy1, dx1) : std::atan2(dy1 / scaleY, dx1 / scaleX);
    const double a2 = scaleX == scaleY ? std::atan2(dy2, dx2) : std::atan2(dy2 / scaleY, dx2 / scaleX);
    double d = std::fabs(a2 - a1);
    d = d > kPi ? 2.0 * kPi - d : d;
    acc.turnSum += d;
    ++acc.turnN;
    acc.sharp50 += d * 180.0 / kPi > 50.0 ? 1 : 0;
  }
}

double subTinDepth(const SubTinSpec &spec, int f, const Point &q)
{
  if (spec.ll == nullptr)
  {
    return geomorphDepthAt(spec.mesh, spec.wf, f, q);
  }
  const double zN = baryDepth(spec.mesh.tin, f, q);
  const HormannSample hs = hormannAtDepth(*spec.ll, {static_cast<double>(q.x), static_cast<double>(q.y)}, zN);
  return hs.ok ? hs.c1 : zN;
}

// Lattice vertices of one face (barycentric grid of size k), sampled through the spec's field.
std::vector<int> latticeVertices(const SubTinSpec &spec, int f, int k, Triangulation &t, std::vector<double> &depth)
{
  const Triangle &tri = spec.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = spec.mesh.tin.ct.mesh.vertices;
  const Point a = v[static_cast<std::size_t>(tri.a)];
  const Point b = v[static_cast<std::size_t>(tri.b)];
  const Point c = v[static_cast<std::size_t>(tri.c)];
  std::vector<int> id(static_cast<std::size_t>((k + 1) * (k + 1)), -1);
  for (int i = 0; i <= k; ++i)
  {
    for (int j = 0; j <= k - i; ++j)
    {
      const double l1 = static_cast<double>(i) / k;
      const double l2 = static_cast<double>(j) / k;
      const double l0 = 1.0 - l1 - l2;
      const Point q{static_cast<std::int64_t>(std::llround(l0 * a.x + l1 * b.x + l2 * c.x)),
                    static_cast<std::int64_t>(std::llround(l0 * a.y + l1 * b.y + l2 * c.y))};
      id[static_cast<std::size_t>(i * (k + 1) + j)] = static_cast<int>(t.vertices.size());
      t.vertices.push_back(q);
      depth.push_back(subTinDepth(spec, f, q));
    }
  }
  return id;
}

// One face's barycentric lattice appended to the sub-TIN (own vertex copies per face — see header).
void faceLattice(const SubTinSpec &spec, int f, int k, Triangulation &t, std::vector<double> &depth)
{
  const std::vector<int> id = latticeVertices(spec, f, k, t, depth);
  const auto at = [&](int i, int j) { return id[static_cast<std::size_t>(i * (k + 1) + j)]; };
  for (int i = 0; i < k; ++i)
  {
    for (int j = 0; j < k - i; ++j)
    {
      t.triangles.push_back(Triangle{at(i, j), at(i + 1, j), at(i, j + 1)});
      if (i + j < k - 1)
      {
        t.triangles.push_back(Triangle{at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
      }
    }
  }
}

} // namespace

TinField sampledSubTin(const SubTinSpec &spec, int k, const std::vector<int> *faces)
{
  Triangulation t;
  std::vector<double> depth;
  if (faces != nullptr)
  {
    for (const int f : *faces)
    {
      faceLattice(spec, f, k, t, depth);
    }
  }
  else
  {
    for (int f = 0; f < static_cast<int>(spec.mesh.tin.ct.mesh.triangles.size()); ++f)
    {
      faceLattice(spec, f, k, t, depth);
    }
  }
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
}

IsoStats isoStats(const std::vector<Segment> &segs, double scale) { return isoStatsPerAxis(segs, scale, scale); }

IsoStats isoStatsPerAxis(const std::vector<Segment> &segs, double scaleX, double scaleY)
{
  const std::vector<std::vector<Point>> polys = stitchSegments(segs);
  IsoStats st;
  st.components = polys.size();
  TurnAccumulator turns;
  for (const std::vector<Point> &poly : polys)
  {
    const double lenM = polylineLengthM(poly, scaleX, scaleY);
    st.lengthM += lenM;
    st.tiny += lenM < 20.0 ? 1 : 0;
    accumulateTurns(poly, scaleX, scaleY, turns);
  }
  st.meanTurnDeg = turns.turnN > 0 ? turns.turnSum / turns.turnN * 180.0 / kPi : 0.0;
  st.sharpTurns50 = turns.sharp50;
  st.turnDegPerKm = st.lengthM > 0.0 ? turns.turnSum * 180.0 / kPi / (st.lengthM / 1000.0) : 0.0;
  return st;
}

std::vector<Segment> toSegments(const IsoLevel &iso)
{
  std::vector<Segment> out;
  for (const IsoSeg &s : iso.segs)
  {
    const Segment seg{
        Point{static_cast<std::int64_t>(std::llround(s.ax)), static_cast<std::int64_t>(std::llround(s.ay))},
        Point{static_cast<std::int64_t>(std::llround(s.bx)), static_cast<std::int64_t>(std::llround(s.by))}};
    if (!(seg.a == seg.b))
    {
      out.push_back(seg);
    }
  }
  return out;
}

} // namespace leadline
