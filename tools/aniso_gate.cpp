// Gate 030: anisotropic interpolation along slope/channel vs isotropic.
//
// Builds the analytic seabed (slope + curved channel + bank + wall) and, at query points
// inside faces, compares ground truth (seabedDepth) against three estimators:
//   - P1     : naive barycentric linear (Stage-3 isotropic baseline, baryDepth)
//   - isoMLS : the steered MLS operator with aMax=1 (anisotropy OFF)
//   - aniMLS : the steered MLS operator with aMax>1 (anisotropy ON, along structure)
//
// isoMLS vs aniMLS isolates the *directional* contribution (same operator; only the
// kernel stretch along the isobath differs). P1 is the Stage-3 reference. The gate prints
// RMSE over all points and over the high-coherence band (slopes/channel walls, where
// directionality can matter), and exports per-point rows for tools/plot_aniso.py.
// Honest finding lives in the printed numbers, not in tuning. Logic computes; Python draws.

#include <cmath>
#include <cstdio>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField isoField; // aMax = 1 -> isotropic MLS
  AnisoField aniField; // aMax > 1 -> steered along structure
  SeabedParams params;
  Quantizer quant{1000.0, 0.0, 0.0};
};

AnisoField field(const TinField &tin, const Dcel &d, double aMax)
{
  AnisoParams ap;
  ap.method = SurfaceMethod::MlsC0;
  ap.aMax = aMax;
  return buildAnisoField(tin, d, ap);
}

Mesh buildMesh()
{
  const SeabedParams params;
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(params, spec);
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
  AnisoField iso = field(tin, d, 1.0);
  AnisoField ani = field(tin, d, 4.0);
  return Mesh{std::move(tin), std::move(d), std::move(iso), std::move(ani), params, quant};
}

struct Row
{
  double wx, wy, truth, p1, isoMls, aniMls, coherence;
};

// Mean coherence over the three corners of the face (drives the steered kernel).
double faceCoherence(const Mesh &m, int f)
{
  const Triangle &t = m.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  double s = 0.0;
  for (const int v : {t.a, t.b, t.c})
  {
    s += m.aniField.dirs[static_cast<std::size_t>(v)].coherence;
  }
  return s / 3.0;
}

std::vector<Row> sampleRows(const Mesh &m)
{
  std::vector<Row> rows;
  for (int j = 1; j < 100; ++j)
  {
    for (int i = 1; i < 100; ++i)
    {
      const double wx = 10.0 * i + 5.0;
      const double wy = 10.0 * j + 5.0;
      const Point q = m.quant.toGrid(wx, wy);
      const int f = locateFace(m.dcel, q, 0);
      if (f < 0)
      {
        continue;
      }
      const double truth = seabedDepth(m.params, wx, wy);
      const double p1 = baryDepth(m.tin, f, q);
      const double isoMls = anisoEstimateAt(m.tin, m.dcel, m.isoField, f, q);
      const double aniMls = anisoEstimateAt(m.tin, m.dcel, m.aniField, f, q);
      rows.push_back(Row{wx, wy, truth, p1, isoMls, aniMls, faceCoherence(m, f)});
    }
  }
  return rows;
}

enum class Col
{
  P1,
  IsoMls,
  AniMls
};

double pick(const Row &r, Col c) { return c == Col::P1 ? r.p1 : (c == Col::IsoMls ? r.isoMls : r.aniMls); }

// RMSE over rows whose coherence >= cMin (cMin = 0 -> all points).
double rmse(const std::vector<Row> &rows, Col c, double cMin)
{
  double s = 0.0;
  int n = 0;
  for (const Row &r : rows)
  {
    if (r.coherence < cMin)
    {
      continue;
    }
    const double e = pick(r, c) - r.truth;
    s += e * e;
    ++n;
  }
  return n == 0 ? 0.0 : std::sqrt(s / static_cast<double>(n));
}

int countBand(const std::vector<Row> &rows, double cMin)
{
  int n = 0;
  for (const Row &r : rows)
  {
    n += (r.coherence >= cMin) ? 1 : 0;
  }
  return n;
}

void report(const std::vector<Row> &rows, double cMin)
{
  const double p1 = rmse(rows, Col::P1, cMin);
  const double iso = rmse(rows, Col::IsoMls, cMin);
  const double ani = rmse(rows, Col::AniMls, cMin);
  std::printf("  coherence >= %.2f  (%d pts):  P1=%.4f  isoMLS=%.4f  aniMLS=%.4f  "
              "dir gain vs isoMLS=%+.1f%%\n",
              cMin, countBand(rows, cMin), p1, iso, ani, iso > 0.0 ? 100.0 * (iso - ani) / iso : 0.0);
}

void writeRows(const std::vector<Row> &rows, const char *path)
{
  std::FILE *f = std::fopen(path, "w");
  if (f == nullptr)
  {
    return;
  }
  std::fprintf(f, "wx wy truth p1 iso_mls ani_mls coherence\n");
  for (const Row &r : rows)
  {
    std::fprintf(f, "%.4f %.4f %.6f %.6f %.6f %.6f %.4f\n", r.wx, r.wy, r.truth, r.p1, r.isoMls, r.aniMls, r.coherence);
  }
  std::fclose(f);
}

} // namespace

int main()
{
  const Mesh m = buildMesh();
  const std::vector<Row> rows = sampleRows(m);
  std::printf("aniso_gate: %zu query points on analytic seabed (slope+channel+bank+wall)\n", rows.size());
  report(rows, 0.0);
  report(rows, 0.5);
  report(rows, 0.8);
  writeRows(rows, "gates/aniso_analytic.dat");
  return 0;
}
