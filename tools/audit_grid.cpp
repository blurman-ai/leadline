// Аудит пайплайна на РЕАЛЬНОМ батиметрическом гриде. Читает .grid, строит меш (АВТО-уровни из диапазона
// глубин, БЕЗ аналитической стены), гоняет все стадии и печатает аномалии: TIN (вырожденные грани),
// поверхность (иглы/складки/двугранный угол), числовые (NaN/overshoot), банки (число/абсурдные амплитуды),
// originals-exact, RMSE geo-vs-naive. Логика — C++. Для ночного прогона по N тайлам (см. tools/audit_run.sh).
//
// Печатает ОДНУ строку метрик (machine) + строки ANOMALY (human). Код возврата 0 всегда (батч продолжается).
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

struct Range
{
  double lo = 0.0;
  double hi = 0.0;
};

Range depthRange(const TruthField &t)
{
  Range r{1e30, -1e30};
  for (int j = 0; j < t.ny(); ++j)
  {
    for (int i = 0; i < t.nx(); ++i)
    {
      const double v = t.at(i, j);
      r.lo = v < r.lo ? v : r.lo;
      r.hi = v > r.hi ? v : r.hi;
    }
  }
  return r;
}

// 6 округлённых уровней внутри (lo,hi), без дублей.
std::vector<double> autoLevels(const Range &r)
{
  std::vector<double> out;
  for (int k = 1; k <= 6; ++k)
  {
    const double v = std::round(r.lo + k * (r.hi - r.lo) / 7.0);
    if (out.empty() || v != out.back())
    {
      out.push_back(v);
    }
  }
  return out;
}

Stage4Mesh buildRealMesh(const TruthField &truth, const std::vector<double> &levels)
{
  const Quantizer quant(100.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = levels;
  opts.soundingStep = truth.nx() / 15 > 4 ? truth.nx() / 15 : 4;
  opts.depareZmin = levels.front();
  opts.depareZmax = levels.back();
  SparseChart chart = buildSparseChart(truth, quant, opts); // БЕЗ стены (реальный DTM)
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af), quant, std::move(chart)};
}

int degenerateFaces(const TinField &tin)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  int n = 0;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    if (orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                 v[static_cast<std::size_t>(t.c)]) == 0)
    {
      ++n;
    }
  }
  return n;
}

struct SampleStats
{
  int nan = 0;
  double gmin = 1e30;
  double gmax = -1e30;
  double sseGeo = 0.0;
  double sseNaive = 0.0;
  int n = 0;
};

// Сэмпл поверхности по узлам грида: NaN/Inf, min/max (overshoot), SSE geo/naive vs truth.
SampleStats sampleSurface(const Stage4Mesh &m, const WallField &wf, const TruthField &truth)
{
  SampleStats s;
  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const Point q = m.quant.toGrid(truth.worldX(i), truth.worldY(j));
      const int f = locateFace(m.dcel, q, hint);
      if (f < 0)
      {
        continue;
      }
      hint = f;
      const double g = geomorphDepthAt(m, wf, f, q);
      const double p1 = baryDepth(m.tin, f, q);
      if (!std::isfinite(g))
      {
        ++s.nan;
        continue;
      }
      s.gmin = g < s.gmin ? g : s.gmin;
      s.gmax = g > s.gmax ? g : s.gmax;
      const double tv = truth.at(i, j);
      s.sseGeo += (g - tv) * (g - tv);
      s.sseNaive += (p1 - tv) * (p1 - tv);
      ++s.n;
    }
  }
  return s;
}

int originalsViolations(const Stage4Mesh &m, const WallField &wf)
{
  int bad = 0;
  for (const Sounding &snd : m.chart.soundings)
  {
    const int f = locateFace(m.dcel, snd.pos, 0);
    if (f < 0)
    {
      continue;
    }
    if (std::fabs(geomorphDepthAt(m, wf, f, snd.pos) - snd.depth) > 1e-6)
    {
      ++bad;
    }
  }
  return bad;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: audit_grid <in.grid>\n");
    return 2;
  }
  const std::string path = argv[1];
  TruthField truth(GridSpec{});
  try
  {
    truth = TruthField::readText(path);
  }
  catch (const std::exception &e)
  {
    std::printf("%s LOAD_FAIL %s\n", path.c_str(), e.what());
    return 0;
  }
  const Range r = depthRange(truth);
  const std::vector<double> levels = autoLevels(r);
  if (levels.size() < 2)
  {
    std::printf("%s FLAT_RANGE lo=%.1f hi=%.1f (нет уровней)\n", path.c_str(), r.lo, r.hi);
    return 0;
  }

  const Stage4Mesh m = buildRealMesh(truth, levels);
  const WallField wf = buildWallField(m.dcel, m.tin);
  std::size_t segs = 0;
  for (const Contour &c : m.chart.contours)
  {
    segs += c.segments.size();
  }
  const int degen = degenerateFaces(m.tin);
  const SurfaceDiag sd = surfaceDiagnostics(m, wf, 5.0, 0.05);
  const std::vector<BankLift> lifts = detectBankLifts(m.tin, m.dcel, m.chart);
  double maxAmp = 0.0;
  int absurd = 0;
  const double range = r.hi - r.lo;
  for (const BankLift &l : lifts)
  {
    const double amp = std::fabs(l.target - l.level);
    maxAmp = amp > maxAmp ? amp : maxAmp;
    absurd += amp > 0.5 * range ? 1 : 0;
  }
  const SampleStats s = sampleSurface(m, wf, truth);
  const int origBad = originalsViolations(m, wf);
  const double rmseGeo = s.n ? std::sqrt(s.sseGeo / s.n) : 0.0;
  const double rmseNaive = s.n ? std::sqrt(s.sseNaive / s.n) : 0.0;
  const double margin = 0.05 * range;
  const int overshoot = (s.gmin < r.lo - margin || s.gmax > r.hi + margin) ? 1 : 0;

  std::printf("%s OK nx=%d ny=%d depth=%.0f..%.0f levels=%zu segs=%zu sound=%zu faces=%d | degen=%d slivers=%d "
              "badFolds=%d worstFold=%.3f dihMean=%.2f dihWorst=%.2f | banks=%zu maxAmp=%.2f absurd=%d | nan=%d "
              "overshoot=%d gmin=%.1f gmax=%.1f | origBad=%d rmseNaive=%.3f rmseGeo=%.3f redPct=%.1f\n",
              path.c_str(), truth.nx(), truth.ny(), r.lo, r.hi, levels.size(), segs, m.chart.soundings.size(),
              static_cast<int>(m.tin.ct.mesh.triangles.size()), degen, sd.slivers, sd.geomorphBadFolds,
              sd.worstGeomorphBadFold, sd.geomorphFreeDihedralMeanDeg, sd.geomorphFreeDihedralWorstDeg, lifts.size(),
              maxAmp, absurd, s.nan, overshoot, s.gmin, s.gmax, origBad, rmseNaive, rmseGeo,
              rmseNaive > 0 ? 100.0 * (rmseNaive - rmseGeo) / rmseNaive : 0.0);

  // ANOMALY-строки (human) — то, на что смотреть утром.
  if (degen > 0)
    std::printf("  ANOMALY %s: вырожденные грани TIN=%d\n", path.c_str(), degen);
  if (s.nan > 0)
    std::printf("  ANOMALY %s: NaN/Inf в geomorph=%d\n", path.c_str(), s.nan);
  if (origBad > 0)
    std::printf("  ANOMALY %s: originals НЕ точны=%d (consistency нарушена)\n", path.c_str(), origBad);
  if (overshoot)
    std::printf("  ANOMALY %s: overshoot вне диапазона truth (gmin=%.1f gmax=%.1f vs %.1f..%.1f)\n", path.c_str(),
                s.gmin, s.gmax, r.lo, r.hi);
  if (absurd > 0)
    std::printf("  ANOMALY %s: абсурдные банки=%d (amp>0.5*range=%.1f)\n", path.c_str(), absurd, 0.5 * range);
  if (sd.geomorphBadFolds > 0)
    std::printf("  ANOMALY %s: складки на свободных рёбрах=%d (worst=%.3fм)\n", path.c_str(), sd.geomorphBadFolds,
                sd.worstGeomorphBadFold);
  if (rmseNaive > 0 && rmseGeo > rmseNaive * 1.02)
    std::printf("  ANOMALY %s: geomorph ХУЖЕ наива (rmseGeo=%.3f > rmseNaive=%.3f)\n", path.c_str(), rmseGeo,
                rmseNaive);
  return 0;
}
