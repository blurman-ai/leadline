// Research probe (#195): control a fully RELAXED canonical surface with ONE synthetic soft height
// target on one inserted node. Only that node carries kProfileWarpedStrip; the solve never writes z
// afterwards. The tag is explicitly synthetic test input, not a claim that the node is truly warped.
// Scratch tool: chart held-level budget insertion-index.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "densify.h"
#include "interpolate/height_evidence.h"
#include "interpolate/tension_surface.h"
#include "land_mask.h"
#include "quantizer.h"
#include "validate/strip_bench.h"

namespace ll = leadline;

namespace
{

constexpr int kPcgCap = 2500;
constexpr double kOtherDeltaEpsM = 1e-3;
constexpr double kSchedulerMaxDepthM = 50.0;
constexpr double kSchedulerMaxDensityRatio = 5.0;
constexpr double kPinX = 11136.1504;
constexpr double kPinY = 11839.2716;

struct Probe
{
  ll::SparseChart chart; // chart with the held level removed
  ll::Quantizer quant{1.0, 0.0, 0.0};
  ll::TinField baseTin; // chart's own coarse TIN, the solve's height reference
  ll::CanonicalSurface canon;
  std::size_t node = 0; // selected inserted node, aligned with canon.tin vertices
};

bool fail(const char *what)
{
  std::fprintf(stderr, "FAIL %s\n", what);
  return false;
}

bool failTag(const char *tag, const char *what)
{
  std::fprintf(stderr, "FAIL %s: %s\n", tag, what);
  return false;
}

bool chartHasLevel(const ll::SparseChart &chart, double level)
{
  for (const ll::Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      return true;
    }
  }
  return false;
}

bool buildProbe(const std::string &path, double heldLevel, int budget, int index, Probe &p)
{
  const ll::SparseChart full = ll::readChart(path);
  if (!chartHasLevel(full, heldLevel))
  {
    return fail("absent held level");
  }
  p.chart = ll::holdOutLevel(full, heldLevel).chart;
  p.quant = ll::Quantizer(p.chart.scaleX, p.chart.scaleY, p.chart.originX, p.chart.originY);
  ll::SchedulerParams sched;
  sched.budget = budget;
  sched.maxDepth = kSchedulerMaxDepthM;
  sched.maxDensityRatio = kSchedulerMaxDensityRatio;
  p.canon = ll::buildCanonicalSurface(p.chart, sched);
  if (p.canon.stats.inserted < index + 1)
  {
    return fail("absent insertion index");
  }
  p.node = static_cast<std::size_t>(p.canon.originalNodeCount) + static_cast<std::size_t>(index);
  if (p.node >= p.canon.input.nodes.size())
  {
    return fail("absent insertion node");
  }
  const ll::CdtInput baseIn = ll::cdtInputFromChart(p.chart);
  p.baseTin = ll::buildTinField(ll::delaunayConstrained(baseIn.nodes, baseIn.constraints), baseIn.depth);
  return true;
}

bool sameTopology(const ll::TinField &a, const ll::TinField &b)
{
  const auto &va = a.ct.mesh.vertices;
  const auto &vb = b.ct.mesh.vertices;
  if (va.size() != vb.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < va.size(); ++i)
  {
    if (va[i] != vb[i])
    {
      return false;
    }
  }
  const auto &ta = a.ct.mesh.triangles;
  const auto &tb = b.ct.mesh.triangles;
  if (ta.size() != tb.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < ta.size(); ++i)
  {
    if (ta[i].a != tb[i].a || ta[i].b != tb[i].b || ta[i].c != tb[i].c)
    {
      return false;
    }
  }
  return true;
}

bool checkSurface(const Probe &p, const ll::TensionSurfaceResult &r, const char *tag)
{
  if (!sameTopology(p.canon.tin, r.tin))
  {
    return failTag(tag, "XY or triangles changed");
  }
  if (r.tin.depth.size() != r.tin.ct.mesh.vertices.size())
  {
    return failTag(tag, "depth/vertex size mismatch");
  }
  for (const double z : r.tin.depth)
  {
    if (!std::isfinite(z))
    {
      return failTag(tag, "nonfinite depth");
    }
  }
  for (std::size_t i = 0; i < static_cast<std::size_t>(p.canon.originalNodeCount); ++i)
  {
    if (r.tin.depth[i] != p.canon.input.depth[i])
    {
      return failTag(tag, "original z changed");
    }
  }
  if (r.stats.pcgItersRun >= kPcgCap)
  {
    return failTag(tag, "pcg cap hit");
  }
  return true;
}

int vertexAt(const ll::TinField &tin, ll::Point pt)
{
  const auto &v = tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    if (v[i] == pt)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

// Masked isobath segments at `level` whose source face touches `vertex` (-1 = vertex absent).
int segmentsAt(const ll::TinField &tin, const std::vector<bool> &mask, double level, int vertex)
{
  if (vertex < 0)
  {
    return -1;
  }
  const ll::IsoLevel iso = ll::contourLevel(tin, level, mask);
  const auto &v = tin.ct.mesh.vertices;
  const ll::Point pt = v[static_cast<std::size_t>(vertex)];
  int count = 0;
  for (const ll::IsoSeg &s : iso.segs)
  {
    const ll::Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(s.face)];
    if (v[t.a] == pt || v[t.b] == pt || v[t.c] == pt)
    {
      ++count;
    }
  }
  return count;
}

struct Spread
{
  double maxAbs = 0.0;
  int overEps = 0;
};

Spread freeDelta(const ll::TensionSurfaceResult &r, const std::vector<double> &base, int origN, int skip)
{
  Spread out;
  for (std::size_t i = static_cast<std::size_t>(origN); i < r.tin.depth.size(); ++i)
  {
    if (static_cast<int>(i) == skip)
    {
      continue;
    }
    const double d = std::abs(r.tin.depth[i] - base[i]);
    out.maxAbs = std::max(out.maxAbs, d);
    out.overEps += d > kOtherDeltaEpsM ? 1 : 0;
  }
  return out;
}

ll::TensionSurfaceResult solveTrial(const Probe &p, const ll::TensionSurfaceParams &ten)
{
  return ll::solveCanonicalProductHeights(p.canon, p.baseTin, p.chart, ten);
}

ll::TensionSurfaceResult solveSoft(const Probe &p, double weight, double target)
{
  ll::CanonicalSurface surf = p.canon;
  surf.input.depth[p.node] = target;
  surf.heightEvidence[p.node] |= ll::height_evidence::kProfileWarpedStrip;
  ll::TensionSurfaceParams ten;
  ten.slopeAdaptiveFc = true;
  ten.referenceFromOriginals = true;
  ten.pcgIters = kPcgCap;
  ten.profileWarpWeight = weight;
  return ll::solveCanonicalProductHeights(surf, p.baseTin, p.chart, ten);
}

void printHeader()
{
  std::printf("weight\ttarget\tz\tdmax_other\tn_other_over_1mm\tpcg\tmedian_edge_m\tpower\tsegs_node\t"
              "segs_pin\n");
}

void printRow(double weight, double target, double actual, const Spread &spread, const ll::TensionSurfaceStats &st,
              int segsNode, int segsPin)
{
  std::printf("%.6g\t%.9f\t%.9f\t%.9f\t%d\t%d\t%.9f\t%.9f\t%d\t%d\n", weight, target, actual, spread.maxAbs,
              spread.overEps, st.pcgItersRun, st.medianEdgeM, st.usedDepthPower, segsNode, segsPin);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc != 5)
  {
    fail("usage: probe <chart> <held-level> <budget> <insertion-index>");
    return 1;
  }
  try
  {
    const double held = std::atof(argv[2]);
    const int budget = std::atoi(argv[3]);
    const int index = std::atoi(argv[4]);
    if (!(held > 0.0) || budget <= 0 || index < 0)
    {
      fail("absent numeric input");
      return 1;
    }
    Probe p;
    if (!buildProbe(argv[1], held, budget, index, p))
    {
      return 1;
    }

    ll::TensionSurfaceParams baseTen;
    baseTen.slopeAdaptiveFc = true;
    baseTen.referenceFromOriginals = true;
    baseTen.pcgIters = kPcgCap;
    const ll::TensionSurfaceResult baseline = solveTrial(p, baseTen);
    if (!checkSurface(p, baseline, "baseline"))
    {
      return 1;
    }
    const std::vector<double> &baseZ = baseline.tin.depth;
    const std::vector<bool> mask = ll::landFaceMask(p.canon.tin, p.chart);
    const int selVertex = vertexAt(p.canon.tin, p.canon.input.nodes[p.node]);
    if (selVertex < 0)
    {
      fail("selected node absent from TIN");
      return 1;
    }
    if (static_cast<std::size_t>(selVertex) != p.node)
    {
      fail("selected node not index-aligned with TIN vertices");
      return 1;
    }
    const int pinVertex = vertexAt(p.canon.tin, p.quant.toGrid(kPinX, kPinY));
    const double propZ = p.canon.input.depth[p.node];

    printHeader();
    const int segsNode0 = segmentsAt(baseline.tin, mask, held, selVertex);
    const int segsPin0 = segmentsAt(baseline.tin, mask, held, pinVertex);
    std::printf("baseline\t-\t%.9f\t0.000000000\t0\t%d\t%.9f\t%.9f\t%d\t%d\n", baseZ[selVertex],
                baseline.stats.pcgItersRun, baseline.stats.medianEdgeM, baseline.stats.usedDepthPower, segsNode0,
                segsPin0);

    const double weights[] = {0.0, 0.01, 0.1, 1.0, 4.0};
    const double targets[] = {propZ - 0.2, propZ, propZ + 0.2};
    for (const double weight : weights)
    {
      for (const double target : targets)
      {
        const ll::TensionSurfaceResult r = solveSoft(p, weight, target);
        if (!checkSurface(p, r, "trial"))
        {
          return 1;
        }
        const Spread spread = freeDelta(r, baseZ, p.canon.originalNodeCount, selVertex);
        const int segsNode = segmentsAt(r.tin, mask, held, selVertex);
        const int segsPin = segmentsAt(r.tin, mask, held, pinVertex);
        printRow(weight, target, r.tin.depth[selVertex], spread, r.stats, segsNode, segsPin);
      }
    }
  }
  catch (...)
  {
    fail("absent or unreadable input");
    return 1;
  }
  return 0;
}
