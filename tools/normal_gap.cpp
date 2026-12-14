// NORMAL GAP (#127b feasibility gate): how wrong are the spline's NORMALS on a thinned chart?
//
// The surface between contours is a Clough-Tocher spline, and a CT spline is pinned by two things:
// the vertex depths and the PER-VERTEX GRADIENTS (af.vgrad — the "normals"). The depths are chart
// originals and exact by construction; the gradients are GUESSED wherever no sounding anchors them,
// and that guess is what invents curvature (the #123 escarpment overshoot). Before any scheme to
// supply better gradients (harvest them from detailed charts and transfer), this asks the prior
// question, on real data and with no method in it: HOW wrong are they, and WHERE?
//
// The eye is #124's variant-2 harness: a detailed real chart's own dense TIN is the truth. Thinning
// only REMOVES chart features, and chart originals are exact, so every surviving vertex exists in BOTH
// meshes at the identical integer grid point — they are matched exactly, by key, no tolerance. At each
// such vertex the two surfaces' normals are compared APPLES-TO-APPLES: af.vgrad both sides, i.e. the
// same construction (vertexGrads + tensionGradients) and the same quantity the CT spline actually
// reads. Bucketed by distance (in METRES) to the nearest sounding the THINNED chart still has, since
// the premise is that normals are anchored near data and invented far from it. If the gap does not
// grow with distance from an anchor, there is nothing here to fix and no transfer worth building.
//
// Truth = the SAME chart's dense TIN, so this measures recovery of REAL removed detail, not of a
// fixture we designed to be recoverable. Deterministic; no plotting.
//
// --dtm <grid> answers the harder question the default mode CANNOT (2026-07-18). By default "truth"
// is a DENSER RECONSTRUCTION of the same chart, so a small gap only proves the thinned spline agrees
// with the dense spline — both could be equally wrong about the seabed. With --dtm the truth is a real
// EMODnet DTM (data/real_truth.grid), and the chart's normals are compared against the SEABED's own
// gradient by central differences. The DTM is held-out ground truth, never pipeline input (BRIEF §1/§4).
//
// MEASURED, AND IT OVERTURNS THE DEFAULT MODE'S READING (2026-07-18, data/real_sparse.chart):
//   vs dense TIN  : angle med 0.0-1.4 deg, ratio med 1.00  -> "the normals are already right"
//   vs real DTM   : angle med 10-20 deg,  ratio med 0.13,  57% collapsed to flat
// The agreement in the first row is agreement on being FLAT: both sides report slope 0.0000 m/m, and
// 1864 vertices are skipped as "truth itself is flat" where the real seabed slopes. A denser
// reconstruction of the same chart shares the defect it is being used to detect, so it cannot see it.
// The real gap is a factor of ~8 in magnitude, and it does NOT close as the truth gradient is read at
// coarser scales (swept 122 m -> 3.9 km, ratio stays 0.12-0.14) — so it is not chart-scale smoothing.
// Mechanism is the classic flat-triangle/terracing failure of contour-derived TINs: a contour vertex
// whose TIN neighbours all lie on the SAME isobath has no cross-contour information, so its estimated
// gradient collapses (Ware 1998, docs/refs/TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md). This also explains
// why ct tracks naive so closely elsewhere (tools/curvature_gate.cpp): a CT spline with collapsed
// gradients degenerates toward the linear surface. Registration is checked before any of this is
// believed — chart vertex z vs DTM z, med 0.060 m.
//
// CONFIRMED ACROSS THE CORPUS (60 real EMODnet tiles, `leadline stage1-grid` + this tool, 2026-07-18):
// ratio median 0.01 (p75 0.03, max 0.12) — ZERO tiles reach 0.5; angle median 15.9 deg; collapse
// median 33%, up to 90%. The mechanism's signature is that the spline's gradient MAGNITUDE barely
// tracks the terrain at all: across those tiles the seabed slope spans a factor of 161 (0.0022 ->
// 0.3550 m/m) while the spline's spans only 10.7 (0.0003 -> 0.0032), correlation +0.31. The gradient
// is set by contour geometry, not by how steep the seabed actually is.
//
// AND THE FOLLOW-UP THAT DECIDES WHERE THE FIX LIVES (57 real tiles, 2026-07-18). If the gradient
// collapses, is the missing information ABSENT from the chart or merely unused? Measured by reading
// HSS's own d1/d2 geometry as a DIRECTION (nearest point on the shallow rung -> nearest point on the
// deep one; see crossContourDir) and comparing it to the seabed gradient. Angle to truth, median over
// tiles (lower better; a random direction gives 90):
//   af.vgrad where it survives              15.4 deg   (p25 11.2, p75 20.8)
//   cross-contour dir, SAME vertices        17.4 deg   -> NOT a drop-in replacement: vgrad wins where
//                                                         it lives (cross beats it on only 14/57 tiles)
//   cross-contour dir, where vgrad COLLAPSED 29.0 deg  (p25 19.7, p75 56.4), on 70680 vertices
// On the collapsed population — 57% of sloping-seabed vertices, where vgrad supplies NO direction at
// all — the chart's own adjacent isobath beats random on 56 of 57 tiles and lands under 45 deg on 39.
// So the deficit is LOCAL: nothing has to be imported from another chart, which is independently why
// the self-similar transfer arc stays closed. The shape of the fix is a FALLBACK on collapsed
// vertices, not a replacement of vgrad.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/slope.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Thin the chart the way #124 §2 prescribes: drop whole isobath LEVELS (keep every keepLevel-th rung)
// and drop soundings (keep every keepSounding-th). Deterministic, index-order — no RNG.
std::vector<double> sortedLevels(const SparseChart &full)
{
  std::vector<double> levels;
  for (const Contour &c : full.contours)
  {
    if (std::find(levels.begin(), levels.end(), c.level) == levels.end())
    {
      levels.push_back(c.level);
    }
  }
  std::sort(levels.begin(), levels.end());
  return levels;
}

SparseChart decimate(const SparseChart &full, int keepLevel, int keepSounding)
{
  SparseChart out = full;
  const std::vector<double> levels = sortedLevels(full);
  out.contours.clear();
  for (const Contour &c : full.contours)
  {
    const std::size_t rung =
        static_cast<std::size_t>(std::find(levels.begin(), levels.end(), c.level) - levels.begin());
    if (static_cast<int>(rung) % keepLevel == 0)
    {
      out.contours.push_back(c);
    }
  }
  out.soundings.clear();
  int i = -1;
  for (const Sounding &s : full.soundings)
  {
    ++i;
    if (i % keepSounding == 0)
    {
      out.soundings.push_back(s);
    }
  }
  return out;
}

// MEDIANS, not means: the ratio |g_thin|/|g_truth| has a near-zero denominator whenever truth is
// nearly flat, so a mean of ratios is decided by that tail and says nothing about the typical vertex.
struct Bucket
{
  std::vector<double> angle;
  std::vector<double> ratio;
  // The two magnitudes the ratio is made of, kept separately (m per m). A ratio alone cannot tell a
  // too-flat spline from a truth measured at a finer scale — only the absolute slopes can.
  std::vector<double> magThin;
  std::vector<double> magTruth;
  // angle(chart's own cross-contour direction, seabed gradient), split by whether af.vgrad survived —
  // the two populations answer different questions and must never be pooled.
  std::vector<double> angleCross;     // where vgrad has a direction: is cross better or worse?
  std::vector<double> angleCrossFlat; // where vgrad COLLAPSED: does cross recover a direction at all?
  int collapsed = 0;                  // truth slopes here but the thinned surface went FLAT — the worst failure mode
};

void addTo(Bucket &b, double angleDeg, double r, double mThin = 0.0, double mTruth = 0.0)
{
  b.angle.push_back(angleDeg);
  b.ratio.push_back(r);
  b.magThin.push_back(mThin);
  b.magTruth.push_back(mTruth);
}

double median(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  const std::size_t mid = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + static_cast<long>(mid), v.end());
  return v[mid];
}

double quantile(std::vector<double> &v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  const std::size_t k = std::min(v.size() - 1, static_cast<std::size_t>(q * v.size()));
  std::nth_element(v.begin(), v.begin() + static_cast<long>(k), v.end());
  return v[k];
}

// Distance from p to the nearest chart sounding, in WORLD units. 135: convert both points to world
// per-axis FIRST, then take the Euclidean distance — a grid distance is not convertible by one scale
// when the grid is anisotropic. O(n) per query: fine for a probe, and honest (no spatial index).
double distToNearestSounding(const SparseChart &chart, const Point &p, const Quantizer &quant)
{
  const double pwx = quant.toWorldX(p.x);
  const double pwy = quant.toWorldY(p.y);
  double best = -1.0;
  for (const Sounding &s : chart.soundings)
  {
    const double dx = quant.toWorldX(s.pos.x) - pwx;
    const double dy = quant.toWorldY(s.pos.y) - pwy;
    const double d = std::sqrt(dx * dx + dy * dy);
    best = best < 0.0 || d < best ? d : best;
  }
  return best;
}

double angleBetweenDeg(const std::array<double, 2> &a, const std::array<double, 2> &b)
{
  const double cross = a[0] * b[1] - a[1] * b[0];
  const double dot = a[0] * b[0] + a[1] * b[1];
  return std::atan2(std::fabs(cross), dot) * 180.0 / 3.14159265358979323846;
}

// Seabed gradient (m per m, world axes) at the DTM node nearest a world point, by central differences.
// Returns false at the border, where a centred difference has no neighbours and a one-sided one would
// silently compare a different operator.
// halfWin is the half-width of the difference stencil IN CELLS. It exists because a gradient is only
// defined together with the scale it is measured at: this DTM has 61 x 116 m cells, while the chart's
// vertices are kilometres apart, so a one-cell difference asks the spline to reproduce roughness no
// chart could carry. Sweeping halfWin compares like with like and separates "the normals are wrong"
// from "the truth was read at a finer scale than the chart represents".
bool dtmGradient(const TruthField &t, double wx, double wy, int halfWin, std::array<double, 2> &g)
{
  const long i = std::lround((wx - t.worldX(0)) / t.dx());
  const long j = std::lround((wy - t.worldY(0)) / t.dy());
  if (i < halfWin || j < halfWin || i >= t.nx() - halfWin || j >= t.ny() - halfWin)
  {
    return false;
  }
  const int ci = static_cast<int>(i);
  const int cj = static_cast<int>(j);
  g[0] = (t.at(ci + halfWin, cj) - t.at(ci - halfWin, cj)) / (2.0 * halfWin * t.dx());
  g[1] = (t.at(ci, cj + halfWin) - t.at(ci, cj - halfWin)) / (2.0 * halfWin * t.dy());
  return true;
}

// THE question the collapse verdict raises (2026-07-18): is the missing information absent from the
// chart, or merely unused by the gradient estimator? A collapsed vertex is one whose TIN neighbours
// all sit on its OWN isobath — but the ADJACENT rung is right there in the same chart, and the
// direction from the nearest point of the shallow rung to the nearest point of the deep one is the
// downhill direction the chart itself states. That is not a transferred prior, not a fitted model and
// not new data: it is HSS's own d1/d2 geometry (Hormann 2003) read as a direction instead of a
// distance. If this beats af.vgrad's direction, the deficit is LOCAL and needs no import.
// Returns false where p has no bracketing pair or a rung has no lines.
bool crossContourDir(const LevelLines &ll, const std::array<double, 2> &p, double zAt, std::array<double, 2> &dir)
{
  const HormannSample hs = hormannAtDepth(ll, p, zAt);
  int i1 = -1;
  int i2 = -1;
  for (std::size_t i = 0; i < ll.levels.size(); ++i)
  {
    i1 = ll.levels[i] == hs.l1 ? static_cast<int>(i) : i1;
    i2 = ll.levels[i] == hs.l2 ? static_cast<int>(i) : i2;
  }
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  if (!hs.ok || i1 < 0 || i2 < 0 || !nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i1)], p, q1) ||
      !nearestPointOnLines(ll.byLevel[static_cast<std::size_t>(i2)], p, q2))
  {
    return false;
  }
  dir[0] = q2[0] - q1[0]; // shallow -> deep: the downhill direction the ladder states
  dir[1] = q2[1] - q1[1];
  return std::hypot(dir[0], dir[1]) > 0.0;
}

// Shared by both arms, so the bucket boundaries cannot drift apart between them.
std::size_t bucketIndex(const std::array<double, 3> &edges, double d)
{
  std::size_t b = 0;
  while (b < edges.size() && d > edges[b])
  {
    ++b;
  }
  return b;
}

// Everything the --dtm arm reads but never modifies, so the run function stays within the argument
// budget and the bucket edges cannot drift between the two arms.
struct DtmArm
{
  const SparseChart &chart;
  const TruthField &truth;
  const Stage4Mesh &mesh;
  const LevelLines &ll;
  std::array<double, 3> edges;
  double flatSlope;
};

// File the chart's own cross-contour direction into the bucket, in the series for its population.
// The two series are never pooled: where vgrad lives the question is "is cross better?", where it
// collapsed the question is "does cross recover a direction at all?" — different questions.
void recordCross(const DtmArm &arm, std::size_t v, const std::array<double, 2> &gTruth, Bucket &bucket, bool collapsed)
{
  const Stage4Mesh &mesh = arm.mesh;
  const Point &p = mesh.tin.ct.mesh.vertices[v];
  std::array<double, 2> cross{};
  if (!crossContourDir(arm.ll, {static_cast<double>(p.x), static_cast<double>(p.y)}, mesh.tin.depth[v], cross))
  {
    return;
  }
  // Grid deltas -> world, so the angle compares the same physical direction as gTruth.
  const double ang = angleBetweenDeg({cross[0] / mesh.quant.scaleX(), cross[1] / mesh.quant.scaleY()}, gTruth);
  (collapsed ? bucket.angleCrossFlat : bucket.angleCross).push_back(ang);
}

void usage(const char *exe)
{
  std::fprintf(stderr,
               "usage: %s <chart> [keepLevel=1] [keepSounding=4]\n"
               "  keepLevel=1: keep EVERY isobath (production-realistic — contours are immutable\n"
               "               originals the pipeline never drops; only soundings are sparse); this\n"
               "               isolates the sounding-sparsity effect on the normals.\n"
               "  keepLevel=2: ALSO drop every 2nd isobath rung — a harder semi-synthetic test that\n"
               "               CONFLATES contour-sparsity in (measured 2026-07-18: it roughly doubles\n"
               "               collapse-to-flat vs keepLevel=1, because it removes the contours that\n"
               "               carry the slope — not an estimator weakness). Use 1 to judge the normals.\n"
               "  keepSounding=4: keep every 4th sounding.\n",
               exe);
}

// af.vgrad in WORLD units (m per m): vgrad is depth-per-grid-unit and the grid is anisotropic, so
// each axis carries its own scale.
std::array<double, 2> worldGrad(const Stage4Mesh &mesh, std::size_t v)
{
  return {mesh.af.vgrad[v][0] * mesh.quant.scaleX(), mesh.af.vgrad[v][1] * mesh.quant.scaleY()};
}

// The --dtm arm: chart spline normals vs the REAL seabed gradient, bucketed the same way.
void runAgainstDtm(const DtmArm &arm, int halfWin, std::array<Bucket, 4> &byDist, int &outside)
{
  const Stage4Mesh &mesh = arm.mesh;
  for (std::size_t v = 0; v < mesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = mesh.tin.ct.mesh.vertices[v];
    std::array<double, 2> gTruth{};
    if (!dtmGradient(arm.truth, mesh.quant.toWorldX(p.x), mesh.quant.toWorldY(p.y), halfWin, gTruth))
    {
      ++outside;
      continue;
    }
    const std::array<double, 2> gSpline = worldGrad(mesh, v);
    const double mTruth = std::hypot(gTruth[0], gTruth[1]);
    const double mSpline = std::hypot(gSpline[0], gSpline[1]);
    if (mTruth <= arm.flatSlope)
    {
      continue;
    }
    const std::size_t b = bucketIndex(arm.edges, distToNearestSounding(arm.chart, p, mesh.quant));
    recordCross(arm, v, gTruth, byDist[b], mSpline <= arm.flatSlope);
    if (mSpline <= arm.flatSlope)
    {
      ++byDist[b].collapsed;
      continue;
    }
    // gSpline is already world-frame, so the angle is between the same physical quantity.
    addTo(byDist[b], angleBetweenDeg(gSpline, gTruth), mSpline / mTruth, mSpline, mTruth);
  }
}

void printRow(const char *label, Bucket &b)
{
  const std::size_t n = b.angle.size();
  if (n == 0)
  {
    std::printf("%-12s n=    0 | (none; %d collapsed to flat)\n", label, b.collapsed);
    return;
  }
  const double flatPct = 100.0 * b.collapsed / static_cast<double>(n + static_cast<std::size_t>(b.collapsed));
  std::printf("%-12s n=%5zu | angle med %5.1f p90 %5.1f deg | |g_thin|/|g_truth| med %5.2f p10 %5.2f p90 %6.2f | "
              "slope med: thin %.4f truth %.4f m/m | collapsed %d (%.0f%%)\n"
              "%14s CROSS-CONTOUR angle med: where vgrad lives %5.1f (n=%zu) | where vgrad COLLAPSED %5.1f (n=%zu)\n",
              label, n, median(b.angle), quantile(b.angle, 0.9), median(b.ratio), quantile(b.ratio, 0.1),
              quantile(b.ratio, 0.9), median(b.magThin), median(b.magTruth), b.collapsed, flatPct, "",
              median(b.angleCross), b.angleCross.size(), median(b.angleCrossFlat), b.angleCrossFlat.size());
}

// Chart vertex z against DTM z at the same world point. This chart was extracted from this DTM, so
// they must agree up to the DTM's own cell quantization; if they do not, the world<->grid mapping is
// wrong and every angle and ratio below measures a misalignment rather than the normals.
void reportRegistration(const Stage4Mesh &mesh, const TruthField &truth)
{
  std::vector<double> dz;
  for (std::size_t v = 0; v < mesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = mesh.tin.ct.mesh.vertices[v];
    const long i = std::lround((mesh.quant.toWorldX(p.x) - truth.worldX(0)) / truth.dx());
    const long j = std::lround((mesh.quant.toWorldY(p.y) - truth.worldY(0)) / truth.dy());
    if (i < 0 || j < 0 || i >= truth.nx() || j >= truth.ny())
    {
      continue;
    }
    dz.push_back(std::fabs(mesh.tin.depth[v] - truth.at(static_cast<int>(i), static_cast<int>(j))));
  }
  std::printf("-- registration: |chart vertex z - DTM z| over %zu vertices: med %.3f p90 %.3f max %.3f m\n", dz.size(),
              median(dz), quantile(dz, 0.9), quantile(dz, 0.999));
}

// The whole --dtm arm: registration first, then the sweep over the scale the truth gradient is read at.
void reportDtmArm(const SparseChart &full, const char *chartName, const std::string &dtm,
                  const std::array<double, 3> &edges, double flatSlope)
{
  const TruthField truth = TruthField::readText(dtm);
  const Stage4Mesh mesh = buildMeshFromChart(full);
  const LevelLines ll = buildLevelLines(full);
  std::printf("=== normal gap vs REAL DTM: %s vs %s (cell %.0f x %.0f m) ===\n", chartName, dtm.c_str(), truth.dx(),
              truth.dy());
  reportRegistration(mesh, truth);
  std::printf("-- spline normal af.vgrad vs the SEABED's own gradient, swept over the scale the truth\n");
  std::printf("   gradient is read at. A ratio that climbs toward 1 with the window means the spline is\n");
  std::printf("   not wrong, it is SMOOTHER — it carries chart-scale slope and not DTM-cell roughness.\n");
  for (const int halfWin : {1, 2, 4, 8, 16, 32})
  {
    std::array<Bucket, 4> byDtm;
    int outside = 0;
    runAgainstDtm(DtmArm{full, truth, mesh, ll, edges, flatSlope}, halfWin, byDtm, outside);
    char label[64];
    std::snprintf(label, sizeof(label), "win %.0fm", 2.0 * halfWin * truth.dx());
    printRow(label, byDtm[2]); // the 500-2000 m bucket: where most vertices are
  }
  std::printf("(rows are the 500-2000 m sounding-distance bucket, where most vertices sit)\n");
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    usage(argv[0]);
    return 2;
  }
  std::string dtm;
  for (int i = 2; i + 1 < argc; ++i)
  {
    dtm = std::string(argv[i]) == "--dtm" ? std::string(argv[i + 1]) : dtm;
  }
  const int keepLevel = (argc > 2 && argv[2][0] != '-') ? std::atoi(argv[2]) : 1;
  const int keepSounding = (argc > 3 && argv[3][0] != '-') ? std::atoi(argv[3]) : 4;

  const SparseChart full = readChart(argv[1]);
  constexpr double kFlatSlope = 1e-4;
  const std::array<double, 3> edges{100.0, 500.0, 2000.0}; // METRES from the nearest surviving sounding
  if (!dtm.empty())
  {
    reportDtmArm(full, argv[1], dtm, edges, kFlatSlope);
    return 0;
  }
  const SparseChart thin = decimate(full, keepLevel, keepSounding);
  std::printf("=== normal gap: %s | full %zu contours/%zu soundings -> thin %zu/%zu ===\n", argv[1],
              full.contours.size(), full.soundings.size(), thin.contours.size(), thin.soundings.size());

  const Stage4Mesh truthMesh = buildMeshFromChart(full);
  const Stage4Mesh thinMesh = buildMeshFromChart(thin);

  // Thinning only REMOVES, and chart originals are exact, so a surviving vertex sits at the identical
  // integer point in both meshes: match by key, no tolerance, no nearest-lookup to get wrong.
  std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> truthAt;
  for (std::size_t v = 0; v < truthMesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = truthMesh.tin.ct.mesh.vertices[v];
    truthAt[{p.x, p.y}] = v;
  }

  // "Flat" in WORLD terms, not grid units: vgrad is depth-per-grid-unit, so g*scale is the real
  // slope (m per m). 1e-4 = a 1:10000 slope — below that there is no direction worth comparing.
  std::array<Bucket, 4> byDist;
  int unmatched = 0;
  int truthFlat = 0;
  for (std::size_t v = 0; v < thinMesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = thinMesh.tin.ct.mesh.vertices[v];
    const auto it = truthAt.find({p.x, p.y});
    if (it == truthAt.end())
    {
      ++unmatched; // a vertex the thin build invented (support/densify) — no counterpart to compare
      continue;
    }
    const std::array<double, 2> gTruth = truthMesh.af.vgrad[it->second];
    const std::array<double, 2> gThin = thinMesh.af.vgrad[v];
    // 135: world gradient magnitude is per-axis — dz/dx by scaleX, dz/dy by scaleY.
    const double mTruth = std::hypot(gTruth[0] * truthMesh.quant.scaleX(), gTruth[1] * truthMesh.quant.scaleY());
    const double mThin = std::hypot(gThin[0] * thinMesh.quant.scaleX(), gThin[1] * thinMesh.quant.scaleY());
    if (mTruth <= kFlatSlope)
    {
      ++truthFlat; // truth is flat here: nothing for the thinned surface to get wrong
      continue;
    }
    const std::size_t b = bucketIndex(edges, distToNearestSounding(thin, p, thinMesh.quant));
    if (mThin <= kFlatSlope)
    {
      ++byDist[b].collapsed; // truth slopes, the thinned surface went flat — count it, don't skip it
      continue;
    }
    addTo(byDist[b], angleBetweenDeg(gThin, gTruth), mThin / mTruth);
  }

  std::printf("-- spline normal af.vgrad: THINNED chart vs the SAME vertex on the DENSE chart\n");
  std::printf("   bucketed by distance to the nearest sounding the thinned chart still has\n");
  printRow("d<=100m", byDist[0]);
  printRow("100-500m", byDist[1]);
  printRow("500-2000m", byDist[2]);
  printRow("d>2000m", byDist[3]);
  std::printf("(%d thin vertices had no dense counterpart; %d where truth itself is flat)\n", unmatched, truthFlat);
  return 0;
}
