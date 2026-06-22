#include <cmath>
#include <cstdio>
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

const char *name(Corridor c) { return c == Corridor::Channel ? "channel" : (c == Corridor::Ridge ? "ridge" : "slope"); }

} // namespace

// Знаковый детектор коридора различает то, что знако-слепая coherence путала: ось канала (kc<0,
// обе стороны мелеют наружу) -> Channel; центр банки (kc>0, обе углубляются) -> Ridge; фоновый
// склон вдали от обоих -> Slope. Правило пары линий подтверждает знак по обоим флангам.
LL_TEST(corridor_detects_channel_ridge_slope)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  const Corridor ch = classAt(m, cx400, 400.0);
  const Corridor bk = classAt(m, p.bankX, p.bankY);
  const Corridor sl = classAt(m, 120.0, 120.0);
  std::fprintf(stderr, "  corridor: channel-axis=%s  bank=%s  slope=%s\n", name(ch), name(bk), name(sl));
  CHECK(ch == Corridor::Channel);
  CHECK(bk == Corridor::Ridge);
  CHECK(sl == Corridor::Slope);
}

// Детерминизм: один вход -> один класс.
LL_TEST(corridor_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(classAt(m, p.bankX, p.bankY) == classAt(m, p.bankX, p.bankY));
}
