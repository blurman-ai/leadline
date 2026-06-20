#include <cmath>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

struct Built
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  TruthField truth;
  Quantizer quant;
  SeabedParams params;
};

Built buildAnalytic()
{
  const SeabedParams params;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  TruthField truth = sampleSeabed(params, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 8;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(params, quant));
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel d = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, d, AnisoParams{});
  return Built{std::move(tin), std::move(d), std::move(af), std::move(truth), quant, params};
}

bool finiteStats(const ErrorStats &s)
{
  return std::isfinite(s.rmse) && std::isfinite(s.meanAbs) && std::isfinite(s.maxAbs) && s.rmse >= 0.0;
}

} // namespace

// Харнес валидации работает: считает осмысленные per-region stats для обеих поверхностей.
// ВАЖНАЯ НАХОДКА (см. TIMELOG 2026-06-20): на этих гладких фикстурах геоморф НЕ бьёт наив —
// P1 на Делоне уже почти оптимален. Поэтому здесь НЕ утверждается ложный выигрыш; проверяется
// корректность и детерминизм самого измерителя (он и выявил отрицательный результат).
LL_TEST(error_metrics_harness_valid_and_deterministic)
{
  const Built b = buildAnalytic();
  const ValidationInput vi{b.tin, b.dcel, b.af, b.truth, b.quant, b.params};
  const std::vector<RegionReport> r = regionReports(vi);
  REQUIRE(r.size() == 4);
  bool channelCovered = false;
  for (const RegionReport &rr : r)
  {
    CHECK(finiteStats(rr.naive));
    CHECK(finiteStats(rr.geomorph));
    if (rr.region == Region::Channel)
    {
      channelCovered = rr.naive.n > 0;
    }
  }
  CHECK(channelCovered);

  const std::vector<RegionReport> r2 = regionReports(vi);
  for (std::size_t i = 0; i < r.size(); ++i)
  {
    CHECK(r[i].naive.rmse == r2[i].naive.rmse);       // детерминизм
    CHECK(r[i].geomorph.rmse == r2[i].geomorph.rmse); // детерминизм
  }
}

// Регионы размечаются по аналитическим параметрам (truth-side): осевая канала -> Channel,
// центр банки -> Bank, фон -> Slope, у причала -> Wall.
LL_TEST(error_metrics_region_labels)
{
  const SeabedParams p;
  const double cx = p.channelX0 + p.channelAmp * std::sin(p.channelWave * 300.0);
  CHECK(regionOf(p, cx, 300.0) == Region::Channel);
  CHECK(regionOf(p, p.bankX, p.bankY) == Region::Bank);
  CHECK(regionOf(p, p.wallX, (p.wallY0 + p.wallY1) / 2.0) == Region::Wall);
  CHECK(regionOf(p, 50.0, 50.0) == Region::Slope);
}
