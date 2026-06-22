// Гейт carving тальвегов (029): профиль глубины вдоль каждого carved-канала — исходная глубина
// (immutable узлы) и монотонная descending-chain огибающая (target, ANUDEM §6.2), с пометкой
// нарушений монотонности (ложных барьеров, где нужна Steiner-вставка). Без аргументов —
// аналитическое дно. Логика — C++; рисует plot_carve.py.
//
// Чтобы гейт ВИДИМО демонстрировал механизм даже на гладком аналитическом дне (там каналы уже
// монотонны), добавляем один синтетический канал с искусственным барьером в середину сети.
#include <cmath>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/carve.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Накопленная мировая длина вдоль вершин канала (для оси X профиля).
double segLen(const Quantizer &q, const Point &a, const Point &b)
{
  const double dx = q.toWorldX(a.x) - q.toWorldX(b.x);
  const double dy = q.toWorldY(a.y) - q.toWorldY(b.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Печать одной carved-цепочки: "CHAIN n", затем по строке "s orig target violated".
void printChain(const CarvedChain &c, const std::vector<Point> &V, const Quantizer &q)
{
  std::printf("CHAIN %zu\n", c.points.size());
  double s = 0.0;
  for (std::size_t i = 0; i < c.points.size(); ++i)
  {
    if (i > 0)
    {
      s += segLen(q, V[static_cast<std::size_t>(c.points[i - 1].vertex)],
                  V[static_cast<std::size_t>(c.points[i].vertex)]);
    }
    const CarvePoint &p = c.points[i];
    std::printf("%.2f %.4f %.4f %d\n", s, p.origDepth, p.targetDepth, p.violated ? 1 : 0);
  }
}

// Индекс самого длинного канала сети (для демонстрации барьера); -1, если каналов нет.
int longestChannel(const std::vector<SurfacePath> &net)
{
  int best = -1;
  std::size_t bestLen = 0;
  for (std::size_t i = 0; i < net.size(); ++i)
  {
    if (net[i].isChannel && net[i].vertices.size() > bestLen)
    {
      bestLen = net[i].vertices.size();
      best = static_cast<int>(i);
    }
  }
  return best;
}

// Печать блока "TAG count" + его цепочек.
void printBlock(const char *tag, const std::vector<CarvedChain> &chains, const std::vector<Point> &V,
                const Quantizer &q)
{
  std::printf("%s %zu\n", tag, chains.size());
  for (const CarvedChain &c : chains)
  {
    printChain(c, V, q);
  }
}

// Аналитическое дно через тот же pipeline, что buildStage4Mesh (spec/soundingStep дают каналы).
struct Scene
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
  std::vector<double> levels;
  Quantizer quant{1000.0, 0.0, 0.0};
};

Scene buildScene()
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
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  std::vector<SurfacePath> net = traceNetworkPruned(tin, dcel, af);

  std::vector<double> levels;
  for (const Contour &c : chart.contours)
  {
    levels.push_back(c.level);
  }
  return Scene{std::move(tin), std::move(dcel), std::move(in), std::move(net), std::move(levels), quant};
}

int run()
{
  const Scene s = buildScene();
  const TinField &tin = s.tin;
  const Dcel &dcel = s.dcel;
  const std::vector<SurfacePath> &net = s.net;
  const CarveResult real = carveThalwegs(tin, dcel, net, s.in, s.levels);

  // Синтетический барьер: в копии глубин «поднимаем» среднюю вершину самого длинного канала, чтобы
  // гейт показал детект ложного барьера даже на гладком дне (там реальные каналы уже монотонны).
  TinField bumped = tin;
  std::vector<SurfacePath> barrierNet;
  const int bc = longestChannel(net);
  if (bc >= 0)
  {
    const std::vector<int> &vs = net[static_cast<std::size_t>(bc)].vertices;
    bumped.depth[static_cast<std::size_t>(vs[vs.size() / 2])] -= 2.5;
    barrierNet.push_back(net[static_cast<std::size_t>(bc)]);
  }
  const CarveResult barrier = carveThalwegs(bumped, dcel, barrierNet, s.in, s.levels);

  std::fprintf(stderr, "  carve: каналов=%zu рёбер-помечено=%d наруш(дно)=%d наруш(с барьером)=%d\n",
               real.chains.size(), real.edgesMarked, real.monotonicityViolationsBefore,
               barrier.monotonicityViolationsBefore);
  printBlock("REAL", real.chains, tin.ct.mesh.vertices, s.quant);
  printBlock("BARRIER", barrier.chains, tin.ct.mesh.vertices, s.quant);
  return 0;
}

} // namespace

int main() { return run(); }
