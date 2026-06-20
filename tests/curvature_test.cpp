#include <cmath>
#include <cstdio>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/curvature.h"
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

double kcAt(const Mesh &m, double wx, double wy)
{
  const Point q = m.quant.toGrid(wx, wy);
  const int f = locateFace(m.dcel, q, 0);
  return (f < 0) ? 0.0 : planCurvatureAt(m.tin, m.dcel, m.af, f, q);
}

} // namespace

// Знаковая plan-кривизна различает то, что structure tensor путает: канал (kc<0) vs банка/гребень
// (kc>0) vs транзитный склон (|kc| мал). На том же дне, где coherence у всех ≈ одинакова.
LL_TEST(curvature_sign_separates_channel_bank_slope)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  const double cx400 = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 400.0);
  const double kcChannel = kcAt(m, cx400, 400.0);  // ось канала
  const double kcBank = kcAt(m, p.bankX, p.bankY); // центр банки (гребень)
  const double kcSlope = kcAt(m, 120.0, 120.0);    // фоновый склон, вдали от обоих
  std::fprintf(stderr, "  plan-curv: channel=%+.4g  bank=%+.4g  slope=%+.4g\n", kcChannel, kcBank, kcSlope);
  CHECK(kcChannel < 0.0);                           // канал — отрицательная
  CHECK(kcBank > 0.0);                              // банка/гребень — положительная
  CHECK(std::fabs(kcSlope) < std::fabs(kcChannel)); // на склоне заметно слабее
  CHECK(std::fabs(kcSlope) < std::fabs(kcBank));
}

// Детерминизм.
LL_TEST(curvature_is_deterministic)
{
  const SeabedParams p;
  const Mesh m = analyticMesh();
  CHECK(kcAt(m, p.bankX, p.bankY) == kcAt(m, p.bankX, p.bankY));
}
