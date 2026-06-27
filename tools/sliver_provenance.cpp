// INVESTIGATION (058 follow-up): sliver vertex provenance + planarity, cross-tabulation vs "invalid flat".
// Sliver = face with minimum angle < 10°. Question: on-constraint slivers (longest edge on contour/wall)
// — are they the same "invalid flat" triangles (all 3 vertices at equal depth, no soundings) that
// detectFlatFeatures marked as false bank? INSTRUMENT (ungated), core geometry untouched.
//
// PROVENANCE of a vertex recovered from chart: node — SOUNDING if its coordinate matched a sounding position;
// CONTOUR — if from contour vertex only; WALL — by in.wallNode flag. Dedup in cdtInputFromChart merges
// coincident coordinates, so a node can be both sounding and contour: priority "has sounding"
// (sounding-membership) — it carries real depth.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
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

using CMap = std::map<std::pair<int, int>, bool>;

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

// Provenance: for each node — whether its coordinate was a sounding in the original chart.
std::vector<bool> soundingMembership(const SparseChart &chart, const std::vector<Point> &nodes)
{
  std::map<std::pair<std::int64_t, std::int64_t>, bool> snd;
  for (const Sounding &s : chart.soundings)
  {
    snd[{s.pos.x, s.pos.y}] = true;
  }
  std::vector<bool> isSnd(nodes.size(), false);
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    isSnd[i] = snd.count({nodes[i].x, nodes[i].y}) > 0;
  }
  return isSnd;
}

struct Cell // one cross-tab cell
{
  long flatAllContour = 0; // FLAT and no sounding
  long flatHasSnd = 0;     // FLAT, but has sounding (equal depths regardless)
  long nonflatAllContour = 0;
  long nonflatHasSnd = 0;
  void add(bool flat, bool hasSnd)
  {
    if (flat)
    {
      hasSnd ? ++flatHasSnd : ++flatAllContour;
    }
    else
    {
      hasSnd ? ++nonflatHasSnd : ++nonflatAllContour;
    }
  }
  long total() const { return flatAllContour + flatHasSnd + nonflatAllContour + nonflatHasSnd; }
  long flat() const { return flatAllContour + flatHasSnd; }
  long allContour() const { return flatAllContour + nonflatAllContour; }
};

struct Stats
{
  long verts = 0;
  long faces = 0;
  long slivers = 0;
  Cell onCon; // on-constraint slivers
  Cell interior;
  // overlap: intersection of "sliver-face" and "detectFlatFeatures-face" sets
  long flatFeatures = 0;        // |detectFlatFeatures|
  long flatFeatSliver = 0;      // of those are slivers
  long flatFeatOnConSliver = 0; // of those are on-constraint slivers
  long sliverFlatAny = 0;       // slivers with isFlat (regardless of detectFlatFeatures)

  void add(const Stats &o)
  {
    verts += o.verts;
    faces += o.faces;
    slivers += o.slivers;
    onCon.flatAllContour += o.onCon.flatAllContour;
    onCon.flatHasSnd += o.onCon.flatHasSnd;
    onCon.nonflatAllContour += o.onCon.nonflatAllContour;
    onCon.nonflatHasSnd += o.onCon.nonflatHasSnd;
    interior.flatAllContour += o.interior.flatAllContour;
    interior.flatHasSnd += o.interior.flatHasSnd;
    interior.nonflatAllContour += o.interior.nonflatAllContour;
    interior.nonflatHasSnd += o.interior.nonflatHasSnd;
    flatFeatures += o.flatFeatures;
    flatFeatSliver += o.flatFeatSliver;
    flatFeatOnConSliver += o.flatFeatOnConSliver;
    sliverFlatAny += o.sliverFlatAny;
  }
};

bool faceIsSliver(const Triangle &t, const std::vector<Point> &v)
{
  return minAngle(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                  v[static_cast<std::size_t>(t.c)]) < kMinAngleDeg;
}

// FLAT by the same criterion as bank_pit::isFlat — EXACT depth equality (integer grid/levels).
bool faceIsFlat(const Triangle &t, const std::vector<double> &dep)
{
  const double za = dep[static_cast<std::size_t>(t.a)];
  return za == dep[static_cast<std::size_t>(t.b)] && za == dep[static_cast<std::size_t>(t.c)];
}

void classifyChart(const std::string &path, Stats &st, int examplesWanted)
{
  const SparseChart chart = readChart(path);
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel dcel = buildDcel(ct);
  resolveWallNodeDepth(dcel, in);
  const TinField tin = buildTinField(ct, in.depth);

  const CMap cmap = buildConstraintMap(ct.constrained);
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<bool> isSnd = soundingMembership(chart, v);
  st.verts += static_cast<long>(v.size());
  st.faces += static_cast<long>(tris.size());

  std::vector<bool> sliverFace(tris.size(), false);
  std::vector<bool> onConFace(tris.size(), false);
  int shown = 0;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    if (!faceIsSliver(t, v))
    {
      continue;
    }
    sliverFace[f] = true;
    ++st.slivers;

    const std::pair<int, int> e = longestEdgeIdx(t, v);
    const bool longCon = isCon(cmap, e.first, e.second);
    onConFace[f] = longCon;
    const bool flat = faceIsFlat(t, in.depth);
    const bool hasSnd = isSnd[static_cast<std::size_t>(t.a)] || isSnd[static_cast<std::size_t>(t.b)] ||
                        isSnd[static_cast<std::size_t>(t.c)];
    st.sliverFlatAny += flat ? 1 : 0;
    (longCon ? st.onCon : st.interior).add(flat, hasSnd);

    if (longCon && shown < examplesWanted)
    {
      ++shown;
      const auto pr = [&](int idx)
      {
        std::printf("      n%-7d (%9lld,%9lld) d=%7.2f %s%s\n", idx,
                    static_cast<long long>(v[static_cast<std::size_t>(idx)].x),
                    static_cast<long long>(v[static_cast<std::size_t>(idx)].y), in.depth[static_cast<std::size_t>(idx)],
                    isSnd[static_cast<std::size_t>(idx)] ? "SND" : "ctr",
                    in.wallNode[static_cast<std::size_t>(idx)] ? "/WALL" : "");
      };
      const double mn = minAngle(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                                 v[static_cast<std::size_t>(t.c)]);
      std::printf("  [%s] ON-CON sliver face=%zu minAngle=%.2f° flat=%d longEdge=(n%d,n%d)\n",
                  path.substr(path.find_last_of('/') + 1).c_str(), f, mn, flat ? 1 : 0, e.first, e.second);
      pr(t.a);
      pr(t.b);
      pr(t.c);
    }
  }

  // detectFlatFeatures — the very "invalid flat / false bank" population. Measure overlap with slivers.
  const std::vector<FlatFeature> feats = detectFlatFeatures(tin, dcel);
  st.flatFeatures += static_cast<long>(feats.size());
  for (const FlatFeature &ff : feats)
  {
    const std::size_t f = static_cast<std::size_t>(ff.face);
    if (f < sliverFace.size() && sliverFace[f])
    {
      ++st.flatFeatSliver;
      if (onConFace[f])
      {
        ++st.flatFeatOnConSliver;
      }
    }
  }
}

void printCell(const char *name, const Cell &c)
{
  const double tot = c.total() > 0 ? static_cast<double>(c.total()) : 1.0;
  std::printf("  %-10s total=%-7ld FLAT=%ld (%.1f%%)  all-contour(no snd)=%ld (%.1f%%)\n", name, c.total(), c.flat(),
              100.0 * c.flat() / tot, c.allContour(), 100.0 * c.allContour() / tot);
  std::printf("             flat&allCtr=%-6ld flat&hasSnd=%-6ld nonflat&allCtr=%-6ld nonflat&hasSnd=%-6ld\n",
              c.flatAllContour, c.flatHasSnd, c.nonflatAllContour, c.nonflatHasSnd);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_provenance <chart1> [chart2 ...]\n");
    return 2;
  }
  std::printf(
      "PROVENANCE+PLANARITY of slivers vs invalid-flat. minAngle<%.0f°=sliver. FLAT=exact equality of 3 depths.\n\n",
      kMinAngleDeg);

  Stats agg;
  for (int i = 1; i < argc; ++i)
  {
    Stats one;
    classifyChart(argv[i], one, /*examplesWanted=*/3);
    std::string name = argv[i];
    name = name.substr(name.find_last_of('/') + 1);
    std::printf("  --- %s: V=%ld F=%ld slivers=%ld onCon=%ld interior=%ld flatFeat=%ld flatFeat∩sliver=%ld\n",
                name.c_str(), one.verts, one.faces, one.slivers, one.onCon.total(), one.interior.total(),
                one.flatFeatures, one.flatFeatSliver);
    agg.add(one);
  }

  std::printf(
      "\n=== CROSS-TAB over %d charts: {on-constraint, interior} × {flat,non-flat} × {all-contour,has-snd} ===\n",
      argc - 1);
  std::printf("vertices=%ld faces=%ld SLIVERS=%ld\n", agg.verts, agg.faces, agg.slivers);
  printCell("ON-CON", agg.onCon);
  printCell("INTERIOR", agg.interior);

  std::printf("\n=== INVALID-FLAT OVERLAP (detectFlatFeatures = population of 'false bank') ===\n");
  const double ff = agg.flatFeatures > 0 ? static_cast<double>(agg.flatFeatures) : 1.0;
  const double sl = agg.slivers > 0 ? static_cast<double>(agg.slivers) : 1.0;
  std::printf("  flatFeatures (detection of banks/pits from flat faces) = %ld\n", agg.flatFeatures);
  std::printf("  of those are SLIVERS                                   = %ld (%.1f%% of flatFeat)\n",
              agg.flatFeatSliver, 100.0 * agg.flatFeatSliver / ff);
  std::printf("  of those are on-constraint slivers                     = %ld (%.1f%% of flatFeat)\n",
              agg.flatFeatOnConSliver, 100.0 * agg.flatFeatOnConSliver / ff);
  std::printf("  slivers that are FLAT (isFlat, any longest edge)       = %ld (%.1f%% of slivers)\n", agg.sliverFlatAny,
              100.0 * agg.sliverFlatAny / sl);
  return 0;
}
