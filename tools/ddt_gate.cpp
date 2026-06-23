// Гейт DDT (084, Dyn-Levin-Rippa 1990): TIN до/после ABN edge-swap. Делоне выбирает диагональ
// слепо к рельефу → местами она режет канал/склон ПОПЕРЁК; DDT разворачивает её ВДОЛЬ фичи (нормали
// соседних граней согласованнее, ABN-cost падает). Экспортит две триангуляции (XY вершин в мире +
// глубина + грани) для plot_ddt.py — он диффит рёбра и подсвечивает развёрнутые диагонали.
// ТОЛЬКО логика — рисует Python. argv[1]: "analytic" — аналитическое дно (канал+банка+склон+стена);
// иначе путь к .chart (дефолт реальный US5NY1CM — гавань с драгир. каналами).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/ddt.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Печать триангуляции: 'TAG nv nf flips', nv строк "x y depth", nf строк "a b c".
void emit(const char *tag, const TinField &tin, int flips, double sx, double ox, double oy)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &t = tin.ct.mesh.triangles;
  std::printf("%s %zu %zu %d\n", tag, v.size(), t.size(), flips);
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    std::printf("%.3f %.3f %.3f\n", ox + static_cast<double>(v[i].x) / sx, oy + static_cast<double>(v[i].y) / sx,
                tin.depth[i]);
  }
  for (const Triangle &f : t)
  {
    std::printf("%d %d %d\n", f.a, f.b, f.c);
  }
}

// Аналитическое дно — тот же pipeline, что в тесте/041-гейте.
TinField analyticTin(double &sx, double &ox, double &oy)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  sx = 1000.0;
  ox = 0.0;
  oy = 0.0;
  return buildTinField(ct, in.depth);
}

TinField chartTin(const std::string &path, double &sx, double &ox, double &oy)
{
  const SparseChart chart = readChart(path);
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  sx = chart.scale;
  ox = chart.originX;
  oy = chart.originY;
  return buildTinField(ct, in.depth);
}

} // namespace

int main(int argc, char **argv)
{
  const std::string arg = (argc > 1) ? argv[1] : "data/enc/US5NY1CM.chart";
  const double minGain = (argc > 2) ? std::atof(argv[2]) : 0.01;
  const double alignWeight = (argc > 3) ? std::atof(argv[3]) : 0.0;
  double sx = 1.0, ox = 0.0, oy = 0.0;
  const TinField tin = (arg == "analytic") ? analyticTin(sx, ox, oy) : chartTin(arg, sx, ox, oy);

  const DdtResult r = ddtSwap(tin, sx, minGain, alignWeight);
  std::fprintf(stderr, "ddt[%s]: faces=%zu flips=%d abn %.4e -> %.4e (drop %.1f%%)\n", arg.c_str(),
               tin.ct.mesh.triangles.size(), r.flips, r.abnBefore, r.abnAfter,
               r.abnBefore > 0 ? 100.0 * (r.abnBefore - r.abnAfter) / r.abnBefore : 0.0);

  emit("BEFORE", tin, r.flips, sx, ox, oy);
  emit("AFTER", r.tin, r.flips, sx, ox, oy);
  return 0;
}
