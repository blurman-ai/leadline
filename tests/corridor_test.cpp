#include <cmath>
#include <cstdio>
#include <optional>
#include <utility>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/corridor.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
};

Mesh analyticMesh()
{
  const SeabedParams p;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(p, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 6;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(p, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, d, AnisoParams{});
  return Mesh{std::move(tin), std::move(d), std::move(af), quant};
}

Corridor classAt(const Mesh &m, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  return (f < 0) ? Corridor::Slope : classifyCorridor(CorridorView{m.tin, m.dcel, m.af}, f, q);
}

// Print closure raw data (kc, drop profile, closed pairs, aniso) for shape diagnostics.
void dumpProbe(const Mesh &m, const char *tag, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  if (f < 0)
  {
    std::fprintf(stderr, "    %s: off-mesh\n", tag);
    return;
  }
  const CorridorProbe p = classifyCorridorProbe(CorridorView{m.tin, m.dcel, m.af}, f, q);
  const ClosureStats s = closureStats(p);
  std::fprintf(stderr, "    %s: kc=%+.3f zc=%.2f step=%.0f closedPairs=%d/%d aniso=%.2f drops[", tag, p.kc, p.zc,
               p.step, s.nClosedPairs, s.nPairs, s.aniso);
  for (const double d : p.drop)
  {
    if (std::isfinite(d))
    {
      std::fprintf(stderr, "%+.2f ", d);
    }
    else
    {
      std::fprintf(stderr, "n/a ");
    }
  }
  std::fprintf(stderr, "]\n");
}

const char *name(Corridor c)
{
  switch (c)
  {
  case Corridor::Channel:
    return "channel";
  case Corridor::Pit:
    return "pit";
  case Corridor::Ridge:
    return "ridge";
  case Corridor::Bank:
    return "bank";
  case Corridor::Slope:
  default:
    return "slope";
  }
}

} // namespace

// Closure profile distinguishes shape regardless of orientation: channel axis (kc<0, closed across,
// one pair of axes open) -> Channel; bank center (kc>0, closed in all directions) -> Bank; background
// slope far from both -> Slope. Before closure profile, 2-axis probe flipped axis on coarse grid and
// called channel a pit, bank a ridge (see dumpProbe lines in stderr).
LL_TEST(corridor_detects_channel_bank_slope)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  const Corridor ch = classAt(m, cx400, 400.0);
  const Corridor bk = classAt(m, p.bankX, p.bankY);
  const Corridor sl = classAt(m, 120.0, 120.0);
  std::fprintf(stderr, "  corridor: channel-axis=%s  bank=%s  slope=%s\n", name(ch), name(bk), name(sl));
  dumpProbe(m, "channel-axis", cx400, 400.0);
  dumpProbe(m, "bank", p.bankX, p.bankY);
  CHECK(ch == Corridor::Channel);
  CHECK(bk == Corridor::Bank); // bank = closed shallows (all pairs closed), not elongated ridge
  CHECK(sl == Corridor::Slope);
}

// Determinism: one input -> one class.
LL_TEST(corridor_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(classAt(m, p.bankX, p.bankY) == classAt(m, p.bankX, p.bankY));
}
