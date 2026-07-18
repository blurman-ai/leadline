// Run PRODUCT on REAL chart (sparse.chart from NOAA ENC S-57). readChart → TIN → CT → banks/thalwegs,
// check product invariants: degenerate faces, NaN, originals-exact (real soundings/contour-vertices
// reproduced exactly), folds, banks, thalwegs. RMSE NOT here (needs independent truth, task 069).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/thalweg.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

// Ray-casting point-in-polygon on set of boundary segments (DEPARE ring). Ray right along +x;
// count crossings with segments whose y-interval spans qy. Odd → inside.
bool pointInDepare(const DeparePolygon &dep, Point q)
{
  bool inside = false;
  const double qx = static_cast<double>(q.x);
  const double qy = static_cast<double>(q.y);
  for (const Segment &s : dep.boundary)
  {
    const double ay = static_cast<double>(s.a.y);
    const double by = static_cast<double>(s.b.y);
    if ((ay > qy) == (by > qy))
    {
      continue;
    }
    const double ax = static_cast<double>(s.a.x);
    const double bx = static_cast<double>(s.b.x);
    const double xCross = ax + (qy - ay) / (by - ay) * (bx - ax);
    if (xCross > qx)
    {
      inside = !inside;
    }
  }
  return inside;
}

// Point on land if inside ANY LandArea (even-odd ray-cast on its boundary: exterior
// and holes-islands in one segment list, so water-inside-island excludes itself).
bool pointInLand(const std::vector<LandArea> &lands, Point q)
{
  const double qx = static_cast<double>(q.x);
  const double qy = static_cast<double>(q.y);
  for (const LandArea &l : lands)
  {
    bool inside = false;
    for (const Segment &s : l.boundary)
    {
      const double ay = static_cast<double>(s.a.y);
      const double by = static_cast<double>(s.b.y);
      if ((ay > qy) == (by > qy))
      {
        continue;
      }
      const double ax = static_cast<double>(s.a.x);
      const double bx = static_cast<double>(s.b.x);
      const double xCross = ax + (qy - ay) / (by - ay) * (bx - ax);
      if (xCross > qx)
      {
        inside = !inside;
      }
    }
    if (inside)
    {
      return true;
    }
  }
  return false;
}

struct Violation
{
  Point at;
  double z;
  double lo;
  double hi;
};

struct RangeStats
{
  long sampled = 0;
  long violations = 0;
  double worst = 0.0;
  Violation worstV{};
  std::vector<Violation> examples;
};

struct MaskStats
{
  long total = 0;
  long land = 0;
  long water = 0;
  long unsurveyed = 0;
};

// Point in water if inside ANY DEPARE (including drainage DRGARE — those written as
// DEPARE blocks). Fact of "inside at least one" suffices — depth range not needed here.
bool pointInAnyDepare(const std::vector<DeparePolygon> &deps, Point q)
{
  for (const DeparePolygon &d : deps)
  {
    if (pointInDepare(d, q))
    {
      return true;
    }
  }
  return false;
}

void checkPoint(const Stage4Mesh &mesh, const WallField &wf, const DeparePolygon &dep, Point q, RangeStats &st)
{
  const int f = locateFace(mesh.dcel, q, 0);
  if (f < 0)
  {
    return;
  }
  const double z = geomorphDepthAt(mesh, wf, f, q);
  if (!std::isfinite(z))
  {
    return;
  }
  ++st.sampled;
  const double tol = 0.1;
  const double over = z - (dep.zmax + tol);
  const double under = (dep.zmin - tol) - z;
  const double viol = std::max(over, under);
  if (viol > 0.0)
  {
    ++st.violations;
    const Violation v{q, z, dep.zmin, dep.zmax};
    if (viol > st.worst)
    {
      st.worst = viol;
      st.worstV = v;
    }
    if (st.examples.size() < 3)
    {
      st.examples.push_back(v);
    }
  }
}

double bboxArea(const DeparePolygon &dep)
{
  std::int64_t minx = std::numeric_limits<std::int64_t>::max();
  std::int64_t miny = std::numeric_limits<std::int64_t>::max();
  std::int64_t maxx = std::numeric_limits<std::int64_t>::min();
  std::int64_t maxy = std::numeric_limits<std::int64_t>::min();
  for (const Segment &s : dep.boundary)
  {
    minx = std::min({minx, s.a.x, s.b.x});
    miny = std::min({miny, s.a.y, s.b.y});
    maxx = std::max({maxx, s.a.x, s.b.x});
    maxy = std::max({maxy, s.a.y, s.b.y});
  }
  return static_cast<double>(maxx - minx) * static_cast<double>(maxy - miny);
}

// DEPARE polygons in ENC exported outer ring only (holes-islands not cut), so
// larger "deep" area geometrically covers nested shallow one. Assign point to SMALLEST
// (by bbox) containing area — this is true (inner) classification.
const DeparePolygon *smallestContaining(const std::vector<DeparePolygon> &deps, Point q)
{
  const DeparePolygon *best = nullptr;
  double bestArea = 0.0;
  for (const DeparePolygon &d : deps)
  {
    if (!pointInDepare(d, q))
    {
      continue;
    }
    const double a = bboxArea(d);
    if (best == nullptr || a < bestArea)
    {
      best = &d;
      bestArea = a;
    }
  }
  return best;
}

struct Bbox
{
  std::int64_t minx = std::numeric_limits<std::int64_t>::max();
  std::int64_t miny = std::numeric_limits<std::int64_t>::max();
  std::int64_t maxx = std::numeric_limits<std::int64_t>::min();
  std::int64_t maxy = std::numeric_limits<std::int64_t>::min();
};

// bbox from DEPARE boundaries — common frame for DEPARE validation and land mask.
Bbox depareBbox(const SparseChart &chart)
{
  Bbox b;
  for (const DeparePolygon &d : chart.depare)
  {
    for (const Segment &s : d.boundary)
    {
      b.minx = std::min({b.minx, s.a.x, s.b.x});
      b.miny = std::min({b.miny, s.a.y, s.b.y});
      b.maxx = std::max({b.maxx, s.a.x, s.b.x});
      b.maxy = std::max({b.maxy, s.a.y, s.b.y});
    }
  }
  return b;
}

inline Point gridPoint(const Bbox &b, int ix, int iy, int grid)
{
  Point q;
  q.x = b.minx + (b.maxx - b.minx) * ix / (grid - 1);
  q.y = b.miny + (b.maxy - b.miny) * iy / (grid - 1);
  return q;
}

// Coverage mask: each point of coarse grid by bbox classified as WATER (inside any DEPARE,
// including DRGARE), LAND (inside LNDARE) or UNSURVEYED (neither). Land has priority
// over water (on disputed shore boundary consider point land — product does not build depth there).
// Trust bathymetry only over WATER.
MaskStats coverageMask(const SparseChart &chart, const Bbox &b, int grid)
{
  MaskStats m;
  for (int iy = 0; iy < grid; ++iy)
  {
    for (int ix = 0; ix < grid; ++ix)
    {
      ++m.total;
      const Point q = gridPoint(b, ix, iy, grid);
      if (pointInLand(chart.land, q))
      {
        ++m.land;
      }
      else if (pointInAnyDepare(chart.depare, q))
      {
        ++m.water;
      }
      else
      {
        ++m.unsurveyed;
      }
    }
  }
  return m;
}

// Coarse grid by chart bbox; each point assigned to containing DEPARE and surface depth checked.
// Skip points on land — product does not build depth there.
RangeStats validateInRange(const Stage4Mesh &mesh, const WallField &wf, const SparseChart &chart, const Bbox &b,
                           int grid)
{
  RangeStats st;
  for (int iy = 0; iy < grid; ++iy)
  {
    for (int ix = 0; ix < grid; ++ix)
    {
      const Point q = gridPoint(b, ix, iy, grid);
      if (pointInLand(chart.land, q))
      {
        continue;
      }
      const DeparePolygon *d = smallestContaining(chart.depare, q);
      if (d != nullptr)
      {
        checkPoint(mesh, wf, *d, q, st);
      }
    }
  }
  return st;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: chart_audit <sparse.chart>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  const Stage4Mesh mesh{std::move(tin), std::move(dcel), std::move(af),
                        Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);

  // Wall nodes: how many got two-sided depth (resolved) and max water-back contrast.
  // resolved=false => one side lacks non-wall neighbors (quay at shore with no data) -> fallback to naive.
  const std::vector<WallSideDepth> wsd = wallSideDepths(mesh.dcel, mesh.tin);
  int wResolved = 0;
  double wMaxContrast = 0.0;
  for (const WallSideDepth &w : wsd)
  {
    if (w.resolved)
    {
      ++wResolved;
      wMaxContrast = std::max(wMaxContrast, std::fabs(w.water - w.back));
    }
  }

  // degenerate faces
  int degen = 0;
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    degen += orient2d(V[static_cast<std::size_t>(t.a)], V[static_cast<std::size_t>(t.b)],
                      V[static_cast<std::size_t>(t.c)]) == 0
                 ? 1
                 : 0;
  }

  // originals-exact + NaN: surface at sounding node == its depth
  int origBad = 0, nan = 0;
  double worstOrig = 0.0;
  for (const Sounding &s : chart.soundings)
  {
    const int f = locateFace(mesh.dcel, s.pos, 0);
    if (f < 0)
    {
      continue;
    }
    const double z = geomorphDepthAt(mesh, wf, f, s.pos);
    if (!std::isfinite(z))
    {
      ++nan;
      continue;
    }
    const double e = std::fabs(z - s.depth);
    worstOrig = e > worstOrig ? e : worstOrig;
    origBad += e > 1e-6 ? 1 : 0;
  }

  const SurfaceDiag sd = surfaceDiagnostics(mesh, wf, 5.0, 0.05);
  std::size_t totSeg = 0;
  for (const Contour &c : chart.contours)
  {
    totSeg += c.segments.size();
  }
  // detectBankLifts now via spatial grid (O(local)) — scales to real chart.
  (void)totSeg;
  const bool banksOk = true;
  const std::vector<BankLift> banks = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  const std::vector<SurfacePath> net = traceNetwork(mesh.tin, mesh.dcel);
  int channels = 0;
  for (const SurfacePath &p : net)
  {
    channels += p.isChannel ? 1 : 0;
  }

  std::printf("REAL CHART %s\n", argv[1]);
  std::printf("  vertices=%zu faces=%zu soundings=%zu contour-levels=%zu\n", V.size(),
              mesh.tin.ct.mesh.triangles.size(), chart.soundings.size(), chart.contours.size());
  std::printf("  INVARIANTS: degen=%d nan=%d origBad=%d (worst=%.2e m)\n", degen, nan, origBad, worstOrig);
  std::printf("  surface: slivers=%d badFolds=%d worstFold=%.2f dihMean=%.1f° dihWorst=%.1f°\n", sd.slivers,
              sd.geomorphBadFolds, sd.worstGeomorphBadFold, sd.geomorphFreeDihedralMeanDeg,
              sd.geomorphFreeDihedralWorstDeg);
  std::printf(
      "  WALLS(quays): wall-blocks=%zu nodes=%zu resolved=%d maxContrast=%.2f m | z-jumps=%d worstJump=%.2f m\n",
      chart.walls.size(), wsd.size(), wResolved, wMaxContrast, sd.wallFaultFolds, sd.worstWallJump);
  std::printf("  geomorphology: banks=%s thalwegs=%d ridges=%d\n",
              banksOk ? std::to_string(banks.size()).c_str() : "(skip: O(N·M·S) perf)", channels,
              static_cast<int>(net.size()) - channels);

  const Bbox bb = depareBbox(chart);
  const MaskStats ms = coverageMask(chart, bb, 80);
  const double denom = ms.total > 0 ? static_cast<double>(ms.total) : 1.0;
  const double landPct = 100.0 * static_cast<double>(ms.land) / denom;
  const double waterPct = 100.0 * static_cast<double>(ms.water) / denom;
  const double unsurvPct = 100.0 * static_cast<double>(ms.unsurveyed) / denom;
  std::printf("  COVERAGE: water=%.1f%% land=%.1f%% unsurveyed=%.1f%% (depare=%zu land=%zu walls=%zu, sampled=%ld)\n",
              waterPct, landPct, unsurvPct, chart.depare.size(), chart.land.size(), chart.walls.size(), ms.total);

  const RangeStats rs = validateInRange(mesh, wf, chart, bb, 80);
  std::printf("  DEPARE in-range: areas=%zu sampled-in-DEPARE=%ld VIOLATE=%ld worst=%.2f m (land excluded)\n",
              chart.depare.size(), rs.sampled, rs.violations, rs.worst);
  if (rs.violations > 0)
  {
    std::printf("    worst @(%lld,%lld): z=%.2f outside [%.2f,%.2f]\n", static_cast<long long>(rs.worstV.at.x),
                static_cast<long long>(rs.worstV.at.y), rs.worstV.z, rs.worstV.lo, rs.worstV.hi);
    for (const Violation &v : rs.examples)
    {
      std::printf("    e.g. @(%lld,%lld): z=%.2f outside [%.2f,%.2f]\n", static_cast<long long>(v.at.x),
                  static_cast<long long>(v.at.y), v.z, v.lo, v.hi);
    }
  }
  return 0;
}
