// Gate carving of thalwegs (029): depth profile along each carved-channel — original depth
// (immutable nodes) and monotonic descending-chain envelope (target, ANUDEM §6.2), with mark of
// monotonicity violations (false barriers, where Steiner-insertion needed). No args —
// analytic seabed. Logic — C++; plot_carve.py draws.
//
// To make gate VISIBLY demonstrate mechanism even on smooth analytic seabed (channels already
// monotonic there), add one synthetic channel with artificial barrier in network middle.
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

// Accumulated world distance along channel vertices (for profile X-axis).
double segLen(const Quantizer &q, const Point &a, const Point &b)
{
  const double dx = q.toWorldX(a.x) - q.toWorldX(b.x);
  const double dy = q.toWorldY(a.y) - q.toWorldY(b.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Print one carved-chain: "CHAIN n", then per line "s orig target violated".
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

// Index of longest channel in network (to demonstrate barrier); -1 if no channels.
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

// Print block "TAG count" + its chains.
void printBlock(const char *tag, const std::vector<CarvedChain> &chains, const std::vector<Point> &V,
                const Quantizer &q)
{
  std::printf("%s %zu\n", tag, chains.size());
  for (const CarvedChain &c : chains)
  {
    printChain(c, V, q);
  }
}

// Analytic seabed via same pipeline as buildStage4Mesh (spec/soundingStep yields channels).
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

// Bent-channel with barrier at interior node: 3 nodes (middle offset by y — crease) + 2 shores.
// Depths 13,11,16 → middle (11) shallower than envelope (13) = false barrier; breach-around bypasses.
struct BentBarrier
{
  TinField tin;
  Dcel dcel;
  CdtInput in;
  std::vector<SurfacePath> net;
  std::vector<double> levels;
};

BentBarrier makeBent()
{
  std::vector<Point> pts = {{0, 0}, {1000000, 400000}, {2000000, 0}, {1000000, 1500000}, {1000000, -1500000}};
  std::vector<double> depth = {13.0, 11.0, 16.0, 5.0, 5.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  CdtInput in;
  in.nodes = ct.mesh.vertices;
  in.depth = depth;
  in.wallNode.assign(in.nodes.size(), false);
  TinField tin = buildTinField(ct, depth);
  Dcel dcel = buildDcel(tin.ct);
  std::vector<SurfacePath> net{SurfacePath{{0, 1, 2}, true}};
  return BentBarrier{std::move(tin), std::move(dcel), std::move(in), std::move(net), {10.0, 15.0, 20.0}};
}

int run()
{
  const Scene s = buildScene();
  const TinField &tin = s.tin;
  const Dcel &dcel = s.dcel;
  const std::vector<SurfacePath> &net = s.net;
  const CarveResult real = carveThalwegs(tin, dcel, net, s.in, s.levels);

  // Synthetic barrier: in depth copy "raise" middle vertex of longest channel so
  // gate shows false barrier detection even on smooth seabed (real channels already monotonic there).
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

  // Steiner breach-around on bent-channel with barrier: show REMOVAL (before→after). Bent-
  // geometry (barrier node offset sideways) — there bypass non-collinear and accepted; on real seabed
  // breach often hits contour and skipped (barrier remains, honestly — see stderr).
  const BentBarrier bent = makeBent();
  const SteinerCarveResult st = carveThalwegsSteiner(bent.tin, bent.dcel, bent.net, bent.in, bent.levels);

  std::fprintf(stderr,
               "  carve: channels=%zu edges-marked=%d violations(seabed)=%d violations(barrier)=%d | Steiner bent: "
               "before=%d after=%d inserted=%d\n",
               real.chains.size(), real.edgesMarked, real.monotonicityViolationsBefore,
               barrier.monotonicityViolationsBefore, st.violationsBefore, st.violationsAfter, st.steinerInserted);
  printBlock("REAL", real.chains, tin.ct.mesh.vertices, s.quant);
  printBlock("BARRIER", barrier.chains, tin.ct.mesh.vertices, s.quant);
  printBlock("STEINER_BEFORE", st.chainsBefore, bent.tin.ct.mesh.vertices, s.quant);
  printBlock("STEINER_AFTER", st.chainsAfter, st.input.nodes, s.quant);
  return 0;
}

} // namespace

int main() { return run(); }
