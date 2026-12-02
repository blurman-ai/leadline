#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "densify.h"
#include "land_mask.h"
#include "test_harness.h"
#include "tin_field.h"
#include "validate/isobath_invariants.h"
#include "validate/strip_bench.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

#ifndef LEADLINE_DATA_DIR
#define LEADLINE_DATA_DIR "data"
#endif

using namespace leadline;

namespace
{

// Two triangles sharing edge (0,0)-(60,0): a dense one below (mean edge ~40 m -> stride 1) and a
// large one above (mean edge ~687 m -> stride maxStride). The level 5 isobath crosses both; the
// shared crossing at (30,0) becomes a degree-1 interior end if the large face is dropped alone.
TinField mixedDensityTin()
{
  TinField tin;
  tin.ct.mesh.vertices = {Point{0, 0}, Point{60, 0}, Point{30, -1}, Point{30, 1000}};
  tin.ct.mesh.triangles = {Triangle{0, 2, 1}, Triangle{0, 1, 3}}; // both CCW
  tin.depth = {0.0, 10.0, 9.0, 8.0};                              // level 5 straddles all three corners
  return tin;
}

// The pre-#151 densifyAdaptive body, kept only as the control that proves the checker has teeth.
std::vector<IsoLevel> legacyPerFaceThinning(const TinField &tin, double scale, const DensifyParams &p,
                                            const std::vector<double> &levels)
{
  std::vector<IsoLevel> out;
  const double base = levels.empty() ? 0.0 : levels.front();
  for (const double level : levels)
  {
    const int idx = static_cast<int>(std::lround((level - base) / p.interval));
    const IsoLevel full = contourLevel(tin, level);
    IsoLevel kept;
    kept.level = level;
    for (const IsoSeg &s : full.segs)
    {
      if (s.face >= 0 && s.face < static_cast<int>(tin.ct.mesh.triangles.size()) &&
          idx % faceStride(tin, s.face, scale, p) == 0)
      {
        kept.segs.push_back(s);
      }
    }
    out.push_back(kept);
  }
  return out;
}

TinField tinFromChart(const SparseChart &chart)
{
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  return buildTinField(ct, in.depth);
}

// Soundings on a 100 m lattice (no nodes inside the LNDARE square) with depth rising with x, so
// the 14 m isobath is the vertical line x = 160 — straight through the [120,280]^2 land polygon.
SparseChart landChart()
{
  SparseChart c;
  const Point corners[4] = {Point{120, 120}, Point{280, 120}, Point{280, 280}, Point{120, 280}};
  c.land.push_back(LandArea{{Segment{corners[0], corners[1]}, Segment{corners[1], corners[2]},
                             Segment{corners[2], corners[3]}, Segment{corners[3], corners[0]}}});
  for (int x = 0; x <= 400; x += 100)
  {
    for (int y = 0; y <= 400; y += 100)
    {
      if (x > 120 && x < 280 && y > 120 && y < 280)
      {
        continue; // no soundings on land
      }
      c.soundings.push_back(Sounding{Point{x, y}, 10.0 + 10.0 * x / 400.0});
    }
  }
  return c;
}

} // namespace

// TDD control: the old per-face stride really does break a continuous isobath mid-water, and the
// invariant checker counts the resulting degree-1 interior end. This is the "green check shown red".
LL_TEST(isobath_continuity_legacy_per_face_thinning_has_dangling)
{
  const TinField tin = mixedDensityTin();
  DensifyParams p;
  const std::vector<double> levels = {4.0, 5.0}; // level 5 has lattice ordinal 1 -> dropped in the sparse face
  const std::vector<IsoLevel> legacy = legacyPerFaceThinning(tin, 1.0, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, SparseChart{}, legacy);
  std::printf("legacy per-face thinning: dangling=%ld on_land=%ld\n", st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds > 0);
}

// Production density-adaptive thinning keeps every segment of a level or drops the level whole,
// so the extracted isobath is 1-manifold: no degree-1 ends in open water.
LL_TEST(isobath_continuity_holds_under_adaptive_thinning)
{
  const TinField tin = mixedDensityTin();
  DensifyParams p;
  const std::vector<double> levels = {4.0, 5.0};
  const std::vector<IsoLevel> isos = densifyAdaptive(tin, 1.0, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, SparseChart{}, isos);
  std::printf("adaptive: dangling=%ld segments=%ld\n", st.danglingInteriorEnds, st.segments);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.segments >= 2); // the dense face is still emitted
}

// Unmasked extraction shoots the 14 m isobath through the LNDARE square; the production land mask
// removes every underwater segment that would cross it.
LL_TEST(isobath_land_mask_keeps_underwater_contours_off_lndare)
{
  const SparseChart chart = landChart();
  const TinField tin = tinFromChart(chart);
  DensifyParams p;
  p.maxDepth = 50.0;
  const std::vector<double> levels = {12.0, 14.0};

  const IsobathInvariantStats unmasked = checkIsobathInvariants(tin, chart, densifyAdaptive(tin, 1.0, p, levels));
  std::printf("unmasked land: on_land=%ld\n", unmasked.isobathOnLand);
  CHECK(unmasked.isobathOnLand > 0);

  const std::vector<bool> mask = landFaceMask(tin, chart);
  const IsobathInvariantStats masked =
      checkIsobathInvariants(tin, chart, densifyAdaptive(tin, 1.0, p, levels, mask), mask);
  std::printf("masked land: on_land=%ld dangling=%ld segments=%ld\n", masked.isobathOnLand, masked.danglingInteriorEnds,
              masked.segments);
  CHECK(masked.isobathOnLand == 0);
  CHECK(masked.danglingInteriorEnds == 0); // ends at the mask boundary are legitimate
}

// Synthetic curved-slope scene through the production strip path: no land, so the check is pure
// continuity (every degree-1 end is on the TIN frame or a wall).
LL_TEST(isobath_invariants_hold_on_synthetic_curvy)
{
  const SparseChart chart = buildCurvyScene().chart;
  DensifyParams p;
  StripSurface surf;
  const std::vector<IsoLevel> isos = densifyChartStrip(chart, p, true, surf);
  const IsobathInvariantStats st = checkIsobathInvariants(surf.tin, chart, isos);
  std::printf("curvy: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", st.levels, st.segments,
              st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.isobathOnLand == 0);
}

// The invariant survives real (committed, tiny) ENC geometry through the naive TIN path.
LL_TEST(isobath_continuity_holds_on_real_enc_fixture)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const TinField tin = tinFromChart(chart);
  DensifyParams p;
  const std::vector<double> levels = densifiedLevels(chart, p);
  REQUIRE(!levels.empty());
  const std::vector<IsoLevel> isos = densifyAdaptive(tin, chart.scaleX, p, levels);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, chart, isos);
  std::printf("fixture: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", st.levels, st.segments,
              st.danglingInteriorEnds, st.isobathOnLand);
  CHECK(st.danglingInteriorEnds == 0);
  CHECK(st.isobathOnLand == 0);
}

namespace
{

bool fileExists(const std::string &path)
{
  std::ifstream f(path);
  return f.good();
}

struct RealCase
{
  const char *name;
  double interval;
  double maxDepth;
};

} // namespace

// Production strip path on the five real ENC charts used by the #151 gate. data/ is gitignored, so
// each chart is checked when present and skipped (CI) otherwise. Same interval/cap as the gate runs.
LL_TEST(isobath_invariants_hold_on_real_enc_charts)
{
  const RealCase cases[] = {{"JP44MONC", 2.0, 40.0},
                            {"GR4APP12", 5.0, 60.0},
                            {"NO5D1211", 2.5, 50.0},
                            {"US5BALAD", 0.9, 15.0},
                            {"trench_80", 5.0, 300.0}};
  int checked = 0;
  for (const RealCase &c : cases)
  {
    const std::string path = std::string(LEADLINE_DATA_DIR) + "/enc/crossband/" + c.name + ".chart";
    if (!fileExists(path))
    {
      std::printf("real %s: skipped (missing %s)\n", c.name, path.c_str());
      continue;
    }
    const SparseChart chart = readChart(path);
    DensifyParams p;
    p.interval = c.interval;
    p.maxDepth = c.maxDepth;
    StripSurface surf;
    const std::vector<IsoLevel> isos = densifyChartStrip(chart, p, true, surf);
    const IsobathInvariantStats st = checkIsobathInvariants(surf.tin, chart, isos);
    std::printf("real %s: levels=%ld segments=%ld dangling=%ld on_land=%ld\n", c.name, st.levels, st.segments,
                st.danglingInteriorEnds, st.isobathOnLand);
    CHECK(st.danglingInteriorEnds == 0);
    CHECK(st.isobathOnLand == 0);
    ++checked;
  }
  std::printf("real charts verified: %d/5\n", checked);
}
