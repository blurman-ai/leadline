// SLIVER CLASSIFIER by PRODUCT HARM (task 058). Sliver = face with minimum angle < 10°.
// Author's hypothesis: sliver whose LONGEST EDGE lies ON constrained edge (contour/wall), harmless —
// pinned to existing contour where NO NEW synthetic isobath is drawn. HARMFUL: INTERIOR
// (longest edge NOT constrained) — distort inter-contour surface where synthetic isobaths live.
//
// Skeptic check: for on-constraint slivers watch depth SPREAD ACROSS sliver (max-min vertex depth)
// vs isobath interval — if < interval, no isobath can cross (benign confirmed). Plus
// ACTUAL run of isobath generator (contourLevels over TIN) at chart levels: count how many isobath
// segments fall in on-constraint vs interior slivers. TOOL (ungated lizard), core geometry untouched.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinAngleDeg = 10.0;

double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

double minAngle(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

double len2(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return dx * dx + dy * dy;
}

// Indices of longest edge vertices of face (same logic as sliver.cpp).
std::pair<int, int> longestEdgeIdx(const Triangle &t, const std::vector<Point> &v)
{
  const double ab = len2(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
  const double bc = len2(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
  const double ca = len2(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
  if (ab >= bc && ab >= ca)
  {
    return {t.a, t.b};
  }
  return (bc >= ca) ? std::pair<int, int>{t.b, t.c} : std::pair<int, int>{t.c, t.a};
}

using CMap = std::map<std::pair<int, int>, bool>; // (min,max) -> wall?

CMap buildConstraintMap(const std::vector<ConstraintSegment> &cs)
{
  CMap m;
  for (const ConstraintSegment &c : cs)
  {
    m[{std::min(c.u, c.v), std::max(c.u, c.v)}] = c.wall;
  }
  return m;
}

bool isCon(const CMap &cmap, int u, int v) { return cmap.count({std::min(u, v), std::max(u, v)}) > 0; }

// Exact predicate: does ANY isobath level strictly cross depth interval [dmin,dmax] of sliver vertices?
// If yes — isobath passes THROUGH this sliver (potentially disputed/distorted). levels sorted.
bool levelInside(const std::vector<double> &levels, double dmin, double dmax)
{
  for (const double L : levels)
  {
    if (L > dmin && L < dmax)
    {
      return true;
    }
  }
  return false;
}

// Neighboring isobath levels for depth d -> local interval. If d out of range, take nearest interval.
double localInterval(const std::vector<double> &levels, double d)
{
  if (levels.size() < 2)
  {
    return 0.0;
  }
  double best = levels[1] - levels[0];
  double bestDist = 1e300;
  for (std::size_t i = 0; i + 1 < levels.size(); ++i)
  {
    const double mid = 0.5 * (levels[i] + levels[i + 1]);
    const double dist = std::fabs(d - mid);
    if (dist < bestDist)
    {
      bestDist = dist;
      best = levels[i + 1] - levels[i];
    }
  }
  return best;
}

struct ClassStats
{
  long verts = 0;
  long faces = 0;
  long slivers = 0;
  long onConstraint = 0;  // longest edge constrained
  long interior = 0;      // longest edge NOT constrained
  long onContour = 0;     // longest edge constrained AND not wall
  long onWall = 0;        // longest edge constrained AND wall
  long touchAny = 0;      // any edge constrained
  long fullyInterior = 0; // no edge constrained
  // skeptic: depth spread across on-constraint slivers vs local isobath interval
  long onConSpreadSmall = 0; // |dmax-dmin| < interval  -> benign (no isobath can cross)
  long onConSpreadLarge = 0; // >= interval -> could cram a false isobath
  double onConSpreadSum = 0.0;
  double onConSpreadMax = 0.0;
  long onConLevelCrosses = 0; // EXACT: isobath level strictly inside [dmin,dmax] on-con sliver
  long intLevelCrosses = 0;   // EXACT: same for interior sliver
  // skeptic: interior slivers — depth spread (where synthetic isobaths actually live)
  long intSpreadCrossable = 0; // interior sliver whose depth spread >= interval (isobath may cross)
  // actual isobath hits (from contourLevels run)
  long isoSegTotal = 0;
  long isoSegInOnCon = 0;
  long isoSegInInterior = 0;
  long isoSegInNonSliver = 0;

  // Add counters of one chart to aggregate (max — for onConSpreadMax).
  void add(const ClassStats &o)
  {
    verts += o.verts;
    faces += o.faces;
    slivers += o.slivers;
    onConstraint += o.onConstraint;
    interior += o.interior;
    onContour += o.onContour;
    onWall += o.onWall;
    touchAny += o.touchAny;
    fullyInterior += o.fullyInterior;
    onConSpreadSmall += o.onConSpreadSmall;
    onConSpreadLarge += o.onConSpreadLarge;
    onConSpreadSum += o.onConSpreadSum;
    onConSpreadMax = std::max(onConSpreadMax, o.onConSpreadMax);
    onConLevelCrosses += o.onConLevelCrosses;
    intLevelCrosses += o.intLevelCrosses;
    intSpreadCrossable += o.intSpreadCrossable;
    isoSegTotal += o.isoSegTotal;
    isoSegInOnCon += o.isoSegInOnCon;
    isoSegInInterior += o.isoSegInInterior;
    isoSegInNonSliver += o.isoSegInNonSliver;
  }
};

struct FaceClass
{
  bool sliver = false;
  bool onConstraint = false; // longest edge constrained
  bool interior = false;     // sliver with longest edge interior
};

// Classify ONE sliver face f and update aggregates. Extracted from loop to keep complexity.
void classifySliver(const Triangle &t, const std::vector<Point> &v, const CMap &cmap, const std::vector<double> &dep,
                    const std::vector<double> &levels, ClassStats &st, FaceClass &fcf)
{
  fcf.sliver = true;
  ++st.slivers;

  const std::pair<int, int> e = longestEdgeIdx(t, v);
  const bool longCon = isCon(cmap, e.first, e.second);
  const bool longWall = longCon && cmap.at({std::min(e.first, e.second), std::max(e.first, e.second)});

  const double da = dep[static_cast<std::size_t>(t.a)];
  const double db = dep[static_cast<std::size_t>(t.b)];
  const double dc = dep[static_cast<std::size_t>(t.c)];
  const double dmin = std::min({da, db, dc});
  const double dmax = std::max({da, db, dc});
  const double spread = dmax - dmin;
  const double interval = localInterval(levels, (da + db + dc) / 3.0);
  const bool levelCrosses = levelInside(levels, dmin, dmax);

  if (longCon)
  {
    fcf.onConstraint = true;
    ++st.onConstraint;
    st.onContour += longWall ? 0 : 1;
    st.onWall += longWall ? 1 : 0;
    st.onConSpreadSum += spread;
    st.onConSpreadMax = std::max(st.onConSpreadMax, spread);
    st.onConLevelCrosses += levelCrosses ? 1 : 0;
    st.onConSpreadSmall += (interval > 0.0 && spread < interval) ? 1 : 0;
    st.onConSpreadLarge += (interval > 0.0 && spread < interval) ? 0 : 1;
  }
  else
  {
    fcf.interior = true;
    ++st.interior;
    st.intLevelCrosses += levelCrosses ? 1 : 0;
    st.intSpreadCrossable += (interval > 0.0 && spread >= interval) ? 1 : 0;
  }

  const bool anyCon = isCon(cmap, t.a, t.b) || isCon(cmap, t.b, t.c) || isCon(cmap, t.c, t.a);
  st.touchAny += anyCon ? 1 : 0;
  st.fullyInterior += anyCon ? 0 : 1;
}

void classifyChart(const std::string &path, ClassStats &st)
{
  const SparseChart chart = readChart(path);
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  // wall nodes: depth-stub 0 -> resolve so depth-spread is meaningful (as in chart_audit).
  resolveWallNodeDepth(buildDcel(ct), in);
  const TinField tin = buildTinField(ct, in.depth);

  const CMap cmap = buildConstraintMap(ct.constrained);
  std::vector<double> levels;
  for (const Contour &c : chart.contours)
  {
    levels.push_back(c.level);
  }
  std::sort(levels.begin(), levels.end());
  levels.erase(std::unique(levels.begin(), levels.end()), levels.end());

  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  st.verts += static_cast<long>(v.size());
  st.faces += static_cast<long>(tris.size());

  std::vector<FaceClass> fc(tris.size());
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    if (minAngle(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]) <
        kMinAngleDeg)
    {
      classifySliver(t, v, cmap, in.depth, levels, st, fc[f]);
    }
  }

  // FACT: run of synthetic isobath generator at chart levels; where do segments fall?
  const std::vector<IsoLevel> iso = contourLevels(tin, levels);
  for (const IsoLevel &lvl : iso)
  {
    for (const IsoSeg &s : lvl.segs)
    {
      ++st.isoSegTotal;
      const std::size_t f = static_cast<std::size_t>(s.face);
      if (f >= fc.size() || !fc[f].sliver)
      {
        ++st.isoSegInNonSliver;
      }
      else if (fc[f].onConstraint)
      {
        ++st.isoSegInOnCon;
      }
      else
      {
        ++st.isoSegInInterior;
      }
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_classify <chart1> [chart2 ...]\n");
    return 2;
  }
  std::printf("SLIVERS by PRODUCT HARM: longest edge on-constraint (benign?) vs interior (harmful?)\n");
  std::printf("minAngle<%.0f° = sliver. Isobath levels taken from chart itself.\n\n", kMinAngleDeg);
  std::printf("%-12s %-9s %-9s %-7s %-7s %-7s %-7s\n", "chart", "V", "F", "sliv", "onCon", "int", "int%");

  ClassStats agg;
  for (int i = 1; i < argc; ++i)
  {
    ClassStats one;
    classifyChart(argv[i], one);
    // print per-chart row
    const double intFrac =
        one.slivers > 0 ? 100.0 * static_cast<double>(one.interior) / static_cast<double>(one.slivers) : 0.0;
    std::string name = argv[i];
    name = name.substr(name.find_last_of('/') + 1);
    std::printf("%-12s %-9ld %-9ld %-7ld %-7ld %-7ld %.0f%%\n", name.c_str(), one.verts, one.faces, one.slivers,
                one.onConstraint, one.interior, intFrac);
    agg.add(one);
  }

  const double s = agg.slivers > 0 ? static_cast<double>(agg.slivers) : 1.0;
  std::printf("\n=== TOTAL for %d charts ===\n", argc - 1);
  std::printf("  verts=%ld faces=%ld SLIVERS=%ld\n", agg.verts, agg.faces, agg.slivers);
  std::printf("  on-constraint (longest edge on contour/wall) = %ld (%.1f%%)  [contour=%ld wall=%ld]\n",
              agg.onConstraint, 100.0 * agg.onConstraint / s, agg.onContour, agg.onWall);
  std::printf("  INTERIOR (longest edge free) = %ld (%.1f%%)  <-- product-significant defect\n", agg.interior,
              100.0 * agg.interior / s);
  std::printf("  (secondary) touches ANY constraint=%ld (%.1f%%), fully interior=%ld (%.1f%%)\n", agg.touchAny,
              100.0 * agg.touchAny / s, agg.fullyInterior, 100.0 * agg.fullyInterior / s);

  std::printf("\n=== SKEPTIC: benignness of on-constraint slivers (depth-spread vs isobath interval) ===\n");
  const double oc = agg.onConstraint > 0 ? static_cast<double>(agg.onConstraint) : 1.0;
  std::printf("  spread < interval (isobath WON'T cross -> benign) = %ld (%.1f%% of on-con)\n", agg.onConSpreadSmall,
              100.0 * agg.onConSpreadSmall / oc);
  std::printf("  spread >= interval (can squeeze false isobath)  = %ld (%.1f%% of on-con)\n", agg.onConSpreadLarge,
              100.0 * agg.onConSpreadLarge / oc);
  std::printf("  mean spread on-con = %.3f m, max = %.3f m\n", agg.onConSpreadSum / oc, agg.onConSpreadMax);
  std::printf("  EXACT: isobath level strictly inside [dmin,dmax] on-con sliver = %ld (%.1f%% of on-con)\n",
              agg.onConLevelCrosses, 100.0 * agg.onConLevelCrosses / oc);

  std::printf("\n=== SKEPTIC: FACT — where synthetic isobaths fall (contourLevels run) ===\n");
  const double it = agg.isoSegTotal > 0 ? static_cast<double>(agg.isoSegTotal) : 1.0;
  std::printf("  isobath segments total=%ld\n", agg.isoSegTotal);
  std::printf("  in on-constraint slivers = %ld (%.2f%%)   <-- disputed (hug contour)\n", agg.isoSegInOnCon,
              100.0 * agg.isoSegInOnCon / it);
  std::printf("  in INTERIOR slivers   = %ld (%.2f%%)\n", agg.isoSegInInterior, 100.0 * agg.isoSegInInterior / it);
  std::printf("  in NON-slivers (norm)    = %ld (%.2f%%)\n", agg.isoSegInNonSliver, 100.0 * agg.isoSegInNonSliver / it);

  std::printf("\n=== SKEPTIC: interior slivers — are isobaths actually drawn there ===\n");
  const double iv = agg.interior > 0 ? static_cast<double>(agg.interior) : 1.0;
  std::printf("  interior with spread>=interval (isobath may pass) = %ld (%.1f%% of interior)\n",
              agg.intSpreadCrossable, 100.0 * agg.intSpreadCrossable / iv);
  std::printf("  EXACT: level strictly inside [dmin,dmax] interior sliver = %ld (%.1f%% of interior)\n",
              agg.intLevelCrosses, 100.0 * agg.intLevelCrosses / iv);
  return 0;
}
