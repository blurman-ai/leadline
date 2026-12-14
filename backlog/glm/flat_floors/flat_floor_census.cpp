// Flat-floor census (backlog/glm/flat_floors): for one chart and one registry surface, measure
// artificial shelves (flat exactly at an isobath level) and unsupported overdeep samples, separate
// evidence-declared flats (DEPARE-coded), and print the worst clusters with world coordinates.
// Python plots the ROW lines (plot_census.py); all geometry lives here.
//
// Input modes:
//   --chart PATH        any sparse chart (real ENC or synthetic)
//   --scene             the viewer-export analytic chart (sampleSeabed defaults, thinning 3125)
//   --blind-pit         the #191 blind-pit verification fixture (seabed_verif)
// Optional:
//   --truth-grid PATH   dense TruthField (text grid) for shelf/pit verification vs truth
//   --surface NAME      naive | canonical | strip | tension (default canonical)
//   --step M            lattice step in metres (default 5 for scene/blind-pit, 25 for real charts)
//   --top K             clusters to report (default 8)
//   --rows PATH         write ROW lines for plotting
//
// Build (same pattern as run_blind_pit_probe.sh):
//   c++ -std=c++20 -O2 -I src flat_floor_census.cpp \
//     build/release/libleadline_lab.a build/release/libleadline_product.a -o build/release/flat_floor_census
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "chart_ops.h"
#include "chart_reader.h"
#include "dcel.h"
#include "densify.h"
#include "interpolate/depare_index.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "quantizer.h"
#include "seabed_sampling.h"
#include "seabed_verif.h"
#include "stage4.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chartPath;
  bool scene = false;
  bool blindPit = false;
  std::string truthGridPath;
  std::string surface = "canonical";
  double step = -1.0;
  int top = 8;
  std::string rowsPath;
  bool probeParams = false; // #191 blind-pit probe params (maxDepth 0 + tuned tension knobs)
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    auto next = [&]() { return std::string(argv[++i]); };
    if (s == "--chart")
      a.chartPath = next();
    else if (s == "--scene")
      a.scene = true;
    else if (s == "--blind-pit")
      a.blindPit = true;
    else if (s == "--truth-grid")
      a.truthGridPath = next();
    else if (s == "--surface")
      a.surface = next();
    else if (s == "--step")
      a.step = std::atof(argv[++i]);
    else if (s == "--top")
      a.top = std::atoi(argv[++i]);
    else if (s == "--rows")
      a.rowsPath = next();
    else if (s == "--probe-params")
      a.probeParams = true;
    else
    {
      std::fprintf(stderr, "flat_floor_census: unknown arg %s\n", s.c_str());
      std::exit(2);
    }
  }
  if (a.chartPath.empty() && !a.scene && !a.blindPit)
  {
    std::fprintf(stderr, "usage: flat_floor_census (--chart P | --scene | --blind-pit) [--surface S] "
                         "[--truth-grid P] [--step M] [--top K] [--rows P]\n");
    std::exit(2);
  }
  return a;
}

surface::SurfaceMethod parseSurface(const std::string &name)
{
  if (name == "naive")
    return surface::SurfaceMethod::Naive;
  if (name == "canonical")
    return surface::SurfaceMethod::Canonical;
  if (name == "strip")
    return surface::SurfaceMethod::Strip;
  if (name == "tension")
    return surface::SurfaceMethod::Tension;
  std::fprintf(stderr, "flat_floor_census: unknown surface %s\n", name.c_str());
  std::exit(2);
}

// The viewer-export analytic chart (scene_product_probe pattern).
SparseChart sceneChart()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  return buildStage4Mesh(truth, 3125.0).chart;
}

// The #191 blind-pit fixture chart (single source: seabed_verif.h).
SparseChart blindPitChart(Quantizer &quant)
{
  VerifSeabedParams p;
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleVerifSeabed(p, spec);
  quant = Quantizer(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {2.0, 5.0, 10.0}; // the #191 probe ladder
  opts.soundingStep = 10;
  opts.depareZmin = 2;
  opts.depareZmax = 10;
  // NOTE: no analytic quay wall here — the #191 blind-pit fixture chart carries no walls (adding
  // buildWall's x=770 line would cut straight through the pit footprint at (780,400)).
  return buildBlindPitVerifChart(truth, p, quant, opts);
}

double truthGridAt(const TruthField &t, double wx, double wy)
{
  const GridSpec &s = t.spec();
  const double fx = (wx - s.x0) / s.dx;
  const double fy = (wy - s.y0) / s.dy;
  const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, s.nx - 2);
  const int j = std::clamp(static_cast<int>(std::floor(fy)), 0, s.ny - 2);
  const double tx = fx - i;
  const double ty = fy - j;
  return (1 - tx) * (1 - ty) * t.at(i, j) + tx * (1 - ty) * t.at(i + 1, j) + (1 - tx) * ty * t.at(i, j + 1) +
         tx * ty * t.at(i + 1, j + 1);
}

struct SampleRow
{
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
  double truth = -1.0;
  double shelfLevel = 0.0; // rung the sample sits at, 0 = none
  bool declared = false;   // shelf declared by DEPARE coding
  bool overdeep = false;   // deeper than the containing DEPARE ceiling
};

// DEPARE declares flats at level r when the containing area pins depth to r exactly (dredged
// project depth zmin==zmax), or bounds depth away from crossing r (zmin >= r: floor at/above r,
// zmax <= r: ceiling at/below r).
bool depareDeclaresShelf(const DepareIndex &idx, const Point &p, double r)
{
  const std::optional<DepareRange> a = idx.containing(p);
  if (!a.has_value())
    return false;
  constexpr double tol = 0.01;
  if (a->zmax <= r + tol)
    return true; // ceiling at/below the rung: the area says "no deeper than r"
  if (a->zmin >= r - tol && a->zmax - a->zmin < tol)
    return true;             // dredged flat at r
  return a->zmin >= r - tol; // floor at/above r
}

bool depareOverdeep(const DepareIndex &idx, const Point &p, double z)
{
  const std::optional<DepareRange> a = idx.containing(p);
  return a.has_value() && z > a->zmax + 0.05;
}

} // namespace

int main(int argc, char **argv)
{
  Args args = parseArgs(argc, argv);
  const surface::SurfaceMethod method = parseSurface(args.surface);

  Quantizer quant(1000.0, 0.0, 0.0);
  SparseChart chart;
  if (args.scene)
    chart = sceneChart();
  else if (args.blindPit)
    chart = blindPitChart(quant);
  else
  {
    chart = readChart(args.chartPath);
    quant = Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  }
  if (args.step < 0)
    args.step = (args.scene || args.blindPit) ? 5.0 : 25.0;

  std::optional<TruthField> truthGrid;
  bool analyticWaterOnly = false; // scene/blind-pit: analytic land (truth<=0) is excluded like a masked face
  if (!args.truthGridPath.empty())
    truthGrid = TruthField::readText(args.truthGridPath);
  if (args.scene)
  {
    truthGrid = sampleSeabed(SeabedParams{}, GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0});
    analyticWaterOnly = true;
  }
  else if (args.blindPit)
  {
    truthGrid = sampleVerifSeabed(VerifSeabedParams{}, GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0});
    analyticWaterOnly = true;
  }

  SurfaceParams params;
  if (args.probeParams)
  {
    // Exactly the #191 blind-pit probe parameters (backlog/glm/derivative_height_contract/blind_pit_probe.cpp).
    params.densify.maxDepth = 0.0;
    params.tension.minSpacingM = 10.0;
    params.tension.maxSpacingM = 40.0;
    params.tension.odtIters = 1;
    params.tension.pcgIters = 250;
    params.tension.harmonicWarmIters = 100;
    params.tension.maxFreeNodes = 12000;
  }
  const SurfaceBuild b = buildSurface(chart, method, params);
  std::printf("BUILD surface=%s detail=%s\n", args.surface.c_str(), b.detail.c_str());
  Dcel dcel = buildDcel(b.tin.ct);
  const std::vector<bool> landMask = landFaceMask(b.tin, chart);
  const DepareIndex depare(chart.depare, quant, 500.0);
  // Per-area max charted sounding depth, computed once: a sample reproducing a charted sounding
  // deeper than its area's ceiling is the chart contradicting itself (soundings outrank area
  // coding), not a product defect. The area id is the DepareIndex tie-order (chart order among
  // odd-parity areas) — approximated here by the most-specific bracket, which is what the clamp
  // uses; for the conflict census a per-bracket max is sufficient.
  std::map<std::pair<double, double>, double> areaMaxSounding;
  for (const Sounding &snd : chart.soundings)
  {
    const std::optional<DepareRange> sa = depare.containing(snd.pos);
    if (sa.has_value())
    {
      auto &m = areaMaxSounding[{sa->zmin, sa->zmax}];
      m = std::max(m, snd.depth);
    }
  }
  // Same for charted CONTOUR levels: a rung deeper than its area's ceiling is the chart
  // contradicting its own DEPARE coding; the surface must follow the rung (originals exact).
  std::map<std::pair<double, double>, double> areaMaxContour;
  for (const Contour &c : chart.contours)
    for (const Segment &seg : c.segments)
    {
      const Point mid{(seg.a.x + seg.b.x) / 2, (seg.a.y + seg.b.y) / 2};
      const std::optional<DepareRange> sa = depare.containing(mid);
      if (sa.has_value())
      {
        auto &m = areaMaxContour[{sa->zmin, sa->zmax}];
        m = std::max(m, c.level);
      }
    }

  // Chart bbox in world metres.
  double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
  for (const Point &v : b.tin.ct.mesh.vertices)
  {
    x0 = std::min(x0, quant.toWorldX(v.x));
    x1 = std::max(x1, quant.toWorldX(v.x));
    y0 = std::min(y0, quant.toWorldY(v.y));
    y1 = std::max(y1, quant.toWorldY(v.y));
  }

  FILE *rows = args.rowsPath.empty() ? nullptr : std::fopen(args.rowsPath.c_str(), "w");
  if (rows)
    std::fprintf(rows, "x,y,z,truth,shelf,declared,overdeep\n");

  std::vector<SampleRow> samples;
  std::vector<SampleRow> pitFootprint;
  int lattice = 0, masked = 0, outside = 0;
  int depareSoundingConflict = 0;
  for (double y = y0 + args.step; y < y1; y += args.step)
    for (double x = x0 + args.step; x < x1; x += args.step)
    {
      const Point g = quant.toGrid(x, y);
      const int face = locateFace(dcel, g, 0);
      if (face < 0)
      {
        ++outside;
        continue;
      }
      if (landMask[static_cast<std::size_t>(face)])
      {
        ++masked;
        continue;
      }
      const std::optional<double> z = sampleDepth(b.tin, dcel, g, face);
      if (!z.has_value())
        continue;
      SampleRow r;
      r.x = x;
      r.y = y;
      r.z = *z;
      if (truthGrid.has_value())
      {
        r.truth = truthGridAt(*truthGrid, x, y);
        if (analyticWaterOnly && r.truth <= 0.0)
        {
          ++masked;
          continue; // analytic land side: not advisory water
        }
      }
      ++lattice;
      for (const double lvl : {5.0, 10.0, 15.0, 20.0, 30.0, 50.0})
        if (std::fabs(*z - lvl) <= 0.15)
        {
          r.shelfLevel = lvl;
          r.declared = depareDeclaresShelf(depare, g, lvl);
          break;
        }
      r.overdeep = depareOverdeep(depare, g, *z);
      // A sample reproducing a charted sounding deeper than the DEPARE ceiling is the chart
      // contradicting itself (soundings outrank area coding), not a product defect.
      const std::optional<DepareRange> sa = depare.containing(g);
      const auto amax = sa.has_value() ? areaMaxSounding.find({sa->zmin, sa->zmax}) : areaMaxSounding.end();
      const auto cmax = sa.has_value() ? areaMaxContour.find({sa->zmin, sa->zmax}) : areaMaxContour.end();
      const bool areaHasDeeperEvidence = (amax != areaMaxSounding.end() && amax->second > sa->zmax + 0.05) ||
                                         (cmax != areaMaxContour.end() && cmax->second > sa->zmax + 0.05);
      if (r.overdeep && areaHasDeeperEvidence)
      {
        ++depareSoundingConflict;
        r.overdeep = false;
      }
      samples.push_back(r);
      if (args.blindPit && verifPitFootprintContains(VerifSeabedParams{}, x, y))
        pitFootprint.push_back(r);
      if (rows)
        std::fprintf(rows, "%.1f,%.1f,%.4f,%.4f,%.1f,%d,%d\n", r.x, r.y, r.z, r.truth, r.shelfLevel, r.declared ? 1 : 0,
                     r.overdeep ? 1 : 0);
    }
  if (rows)
    std::fclose(rows);

  // Census summary: shelves split into declared / unexplained; pits vs truth (if a truth grid is
  // present) and overdeep vs DEPARE.
  int shelf = 0, declared = 0, artificial = 0, pitTruth = 0, overdeep = 0;
  double worstShelfDev = 0, worstPit = 0, worstOver = 0;
  SampleRow worstShelfRow, worstPitRow, worstOverRow;
  for (const SampleRow &r : samples)
  {
    if (r.shelfLevel > 0)
    {
      ++shelf;
      declared += r.declared ? 1 : 0;
      const double dev = r.truth >= 0 ? std::fabs(r.truth - r.shelfLevel) : 0.0;
      // Artificial = flat at a rung while truth is away from that rung (evidence-declared flats
      // count separately; flats where truth itself sits at the rung are benign).
      if (dev > 0.5)
        ++artificial;
      if (dev > worstShelfDev)
      {
        worstShelfDev = dev;
        worstShelfRow = r;
      }
    }
    if (r.truth >= 0 && r.z - r.truth > 1.0)
    {
      ++pitTruth;
      if (r.z - r.truth > worstPit)
      {
        worstPit = r.z - r.truth;
        worstPitRow = r;
      }
    }
    if (r.overdeep)
    {
      ++overdeep;
      if (r.z - worstOver > 0)
      {
        // worst overdepth amount needs the DEPARE ceiling again; report depth alone
        worstOver = r.z;
        worstOverRow = r;
      }
    }
  }

  // Connected shelf clusters (8-neighbourhood on the lattice), largest first.
  std::map<std::pair<int, int>, std::size_t> indexOf;
  for (std::size_t i = 0; i < samples.size(); ++i)
    if (samples[i].shelfLevel > 0)
      indexOf[{static_cast<int>(std::lround(samples[i].x / args.step)),
               static_cast<int>(std::lround(samples[i].y / args.step))}] = i;
  std::vector<std::vector<std::size_t>> clusters;
  std::map<std::size_t, int> clusterOf;
  for (auto &[key, idx] : indexOf)
  {
    if (clusterOf.count(idx))
      continue;
    std::vector<std::size_t> stack{idx};
    clusterOf[idx] = static_cast<int>(clusters.size());
    std::vector<std::size_t> comp{idx};
    while (!stack.empty())
    {
      const std::size_t cur = stack.back();
      stack.pop_back();
      const int cx = static_cast<int>(std::lround(samples[cur].x / args.step));
      const int cy = static_cast<int>(std::lround(samples[cur].y / args.step));
      for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
        {
          auto it = indexOf.find({cx + dx, cy + dy});
          if (it != indexOf.end() && !clusterOf.count(it->second))
          {
            clusterOf[it->second] = static_cast<int>(clusters.size());
            stack.push_back(it->second);
            comp.push_back(it->second);
          }
        }
    }
    clusters.push_back(comp);
  }
  const auto artificialCount = [&](const std::vector<std::size_t> &c)
  {
    int n = 0;
    for (const std::size_t i : c)
    {
      const double dev = samples[i].truth >= 0 ? std::fabs(samples[i].truth - samples[i].shelfLevel) : 0.0;
      if (dev > 0.5)
        ++n;
    }
    return n;
  };
  std::sort(clusters.begin(), clusters.end(),
            [&](const auto &a, const auto &b)
            {
              return artificialCount(a) > artificialCount(b) ||
                     (artificialCount(a) == artificialCount(b) && a.size() > b.size());
            });

  std::printf("CENSUS chart=%s surface=%s lattice=%d maskedLand=%d outside=%d step=%.0f\n",
              args.scene ? "<scene>" : (args.blindPit ? "<blind-pit>" : args.chartPath.c_str()), args.surface.c_str(),
              lattice, masked, outside, args.step);
  std::printf("CENSUS shelfAtRung=%d declaredByDepare=%d artificialVsTruth=%d clusters=%zu\n", shelf, declared,
              artificial, clusters.size());
  if (worstShelfDev > 0)
    std::printf("CENSUS worstShelfVsTruth x=%.0f y=%.0f z=%.2f truth=%.2f level=%.0f dev=%.2f\n", worstShelfRow.x,
                worstShelfRow.y, worstShelfRow.z, worstShelfRow.truth, worstShelfRow.shelfLevel, worstShelfDev);
  if (pitTruth > 0)
    std::printf("CENSUS pitOver1mVsTruth=%d worst x=%.0f y=%.0f z=%.2f truth=%.2f dev=%.2f\n", pitTruth, worstPitRow.x,
                worstPitRow.y, worstPitRow.z, worstPitRow.truth, worstPit);
  std::printf("CENSUS overdeepVsDepare=%d worst x=%.0f y=%.0f z=%.2f depareSoundingConflict=%d\n", overdeep,
              worstOverRow.x, worstOverRow.y, worstOverRow.z, depareSoundingConflict);
  if (args.blindPit)
  {
    // The #191 blind-pit acceptance counts samples INSIDE the closed 10 m ring (truth deeper than
    // the ring level): naive holds every interior sample at the 10 m shelf, the product dips below.
    int fpInside = 0, fpShelfInside = 0;
    for (const SampleRow &r : pitFootprint)
      if (r.truth > 10.5)
      {
        ++fpInside;
        if (r.shelfLevel > 0)
          ++fpShelfInside;
      }
    std::printf("CENSUS blindPitInterior samples=%d shelfAtRung=%d\n", fpInside, fpShelfInside);
  }
  for (int k = 0; k < static_cast<int>(std::min<std::size_t>(args.top, clusters.size())); ++k)
  {
    const auto &c = clusters[k];
    double bx0 = 1e18, by0 = 1e18, bx1 = -1e18, by1 = -1e18, worstDev = 0;
    int declaredIn = 0, artificialIn = 0;
    double lvl = samples[c[0]].shelfLevel;
    for (const std::size_t i : c)
    {
      bx0 = std::min(bx0, samples[i].x);
      by0 = std::min(by0, samples[i].y);
      bx1 = std::max(bx1, samples[i].x);
      by1 = std::max(by1, samples[i].y);
      declaredIn += samples[i].declared ? 1 : 0;
      const double dev = samples[i].truth >= 0 ? std::fabs(samples[i].truth - samples[i].shelfLevel) : 0.0;
      if (dev > 0.5)
        ++artificialIn;
      worstDev = std::max(worstDev, dev);
    }
    std::printf("CLUSTER rank=%d size=%zu level=%.0f bbox=%.0f,%.0f..%.0f,%.0f declared=%d artificial=%d "
                "worstTruthDev=%.2f\n",
                k, c.size(), lvl, bx0, by0, bx1, by1, declaredIn, artificialIn, worstDev);
  }
  return 0;
}
