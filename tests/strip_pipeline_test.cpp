#include <cstdio>
#include <string>
#include <vector>

#include "contour_tin.h"
#include "densify.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "interpolate/sample.h"
#include "stage4.h"
#include "test_harness.h"
#include "validate/iso_eye.h"
#include "validate/strip_bench.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

#ifndef LEADLINE_TEST_SCRATCH_DIR
#define LEADLINE_TEST_SCRATCH_DIR "/tmp"
#endif

using namespace leadline;

namespace
{

StripRefineParams spanningParams(); // defined below (spanning-regime test params)

// The two #148 surfaces: the synthetic curved slope (FULL chart, no holdout — the production path)
// and the real S-57 fixture.
std::vector<SparseChart> pipelineCharts()
{
  std::vector<SparseChart> charts;
  charts.push_back(buildCurvyScene().chart);
  charts.push_back(readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart"));
  return charts;
}

struct ExtremaCounts
{
  std::size_t original = 0;
  std::size_t inserted = 0;
};

// The exact predicate emitExtremaSoundings uses: a node with >=3 neighbours, strictly deeper or
// shallower than ALL of them (nodeAdjacency over undirected TIN edges).
ExtremaCounts extremaByOrigin(const Stage4Mesh &mesh, int originalCount)
{
  const std::size_t n = mesh.tin.ct.mesh.vertices.size();
  std::vector<std::vector<int>> adj(n);
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      adj[static_cast<std::size_t>(e[0])].push_back(e[1]);
      adj[static_cast<std::size_t>(e[1])].push_back(e[0]);
    }
  }
  ExtremaCounts out;
  for (std::size_t i = 0; i < n; ++i)
  {
    if (adj[i].size() < 3)
    {
      continue;
    }
    const double z = mesh.tin.depth[i];
    bool deepest = true;
    bool shallowest = true;
    for (const int j : adj[i])
    {
      deepest = deepest && z > mesh.tin.depth[static_cast<std::size_t>(j)];
      shallowest = shallowest && z < mesh.tin.depth[static_cast<std::size_t>(j)];
    }
    if (deepest || shallowest)
    {
      (static_cast<int>(i) < originalCount ? out.original : out.inserted)++;
    }
  }
  return out;
}

// P1 depth at an arbitrary DOUBLE grid point of a face (test-side measurement; pipeline predicates
// stay integer). On a linear face the depth at the midpoint of an isobath segment equals the level.
double baryDepthDouble(const Stage4Mesh &mesh, int face, double px, double py)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const auto det = [](double ax, double ay, double bx, double by, double cx, double cy)
  { return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax); };
  const double da = det(px, py, static_cast<double>(b.x), static_cast<double>(b.y), static_cast<double>(c.x),
                        static_cast<double>(c.y));
  const double db = det(static_cast<double>(a.x), static_cast<double>(a.y), px, py, static_cast<double>(c.x),
                        static_cast<double>(c.y));
  const double dc = det(static_cast<double>(a.x), static_cast<double>(a.y), static_cast<double>(b.x),
                        static_cast<double>(b.y), px, py);
  const double inv = 1.0 / (da + db + dc);
  return (da * mesh.tin.depth[static_cast<std::size_t>(t.a)] + db * mesh.tin.depth[static_cast<std::size_t>(t.b)] +
          dc * mesh.tin.depth[static_cast<std::size_t>(t.c)]) *
         inv;
}

bool readFile(const std::string &path, std::string &out)
{
  FILE *f = std::fopen(path.c_str(), "rb");
  if (f == nullptr)
  {
    return false;
  }
  char buf[4096];
  std::size_t got = 0;
  while ((got = std::fread(buf, 1, sizeof(buf), f)) > 0)
  {
    out.append(buf, got);
  }
  std::fclose(f);
  return true;
}

// The .iso content contract (main.cpp's writeIso layout) rendered into a string for byte comparison.
std::string isoBytes(const std::vector<IsoLevel> &isos)
{
  std::string out;
  for (const IsoLevel &lv : isos)
  {
    out += "L " + std::to_string(lv.level) + " " + std::to_string(lv.segs.size()) + "\n";
    for (const IsoSeg &s : lv.segs)
    {
      out += std::to_string(s.ax) + " " + std::to_string(s.ay) + " " + std::to_string(s.bx) + " " +
             std::to_string(s.by) + "\n";
    }
  }
  return out;
}

// The mechanisms under test here (profile-z spanning insertions, bend recovery, sounding pull on
// Steiner tails) live in the SPANNING regime; production defaults are ears-only for real-ENC
// safety (#150, 2026-12-01).
StripRefineParams spanningParams()
{
  StripRefineParams p;
  p.spanning = true;
  p.flatEarsOnly = false;
  return p;
}

} // namespace

// originals-exact end-to-end: the strip pipeline (refine + relax) keeps every source chart node —
// soundings, contour vertices, walls — at its exact coordinate and depth, and never adds constraints.

LL_TEST(strip_pipeline_originals_exact)
{
  for (const SparseChart &chart : pipelineCharts())
  {
    const CdtInput base = cdtInputFromChart(chart);
    const StripSurface strip = buildStripSurface(chart, spanningParams(), {});
    REQUIRE(strip.input.nodes.size() > base.nodes.size());
    CHECK(strip.originalNodeCount == static_cast<int>(base.nodes.size()));
    for (std::size_t i = 0; i < base.nodes.size(); ++i)
    {
      CHECK(strip.input.nodes[i].x == base.nodes[i].x);
      CHECK(strip.input.nodes[i].y == base.nodes[i].y);
      CHECK(strip.input.depth[i] == base.depth[i]);
      CHECK(strip.input.wallNode[i] == base.wallNode[i]);
    }
    REQUIRE(strip.input.constraints.size() == base.constraints.size());
    for (std::size_t i = 0; i < base.constraints.size(); ++i)
    {
      CHECK(strip.input.constraints[i].u == base.constraints[i].u);
      CHECK(strip.input.constraints[i].v == base.constraints[i].v);
      CHECK(strip.input.constraints[i].wall == base.constraints[i].wall);
    }
  }
  std::printf("strip_pipeline_originals_exact: curvy + real fixture originals exact, 0 moved\n");
}

// Bracket invariant end-to-end: every extracted .iso segment of the strip pipeline lies on a face
// whose corner depths straddle the level (the marching precondition), and the surface depth sampled
// at the segment midpoint equals the level — a synthetic isobath never leaves its chart bracket.
LL_TEST(strip_pipeline_iso_bracket)
{
  for (const SparseChart &chart : pipelineCharts())
  {
    const StripSurface strip = buildStripSurface(chart, spanningParams(), {});
    const Stage4Mesh mesh =
        buildMeshFromCdtInput(strip.input, Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart);
    const DensifyParams p;
    const std::vector<double> levels = densifiedLevels(chart, p);
    REQUIRE(!levels.empty());
    const std::vector<IsoLevel> isos = densifyAdaptive(strip.tin, chart.scaleX, p, levels);
    long violations = 0;
    long checked = 0;
    for (const IsoLevel &lv : isos)
    {
      for (const IsoSeg &s : lv.segs)
      {
        REQUIRE(s.face >= 0);
        REQUIRE(static_cast<std::size_t>(s.face) < mesh.tin.ct.mesh.triangles.size());
        const std::array<double, 3> d = faceDepths(mesh.tin, s.face);
        const double lo = std::min({d[0], d[1], d[2]});
        const double hi = std::max({d[0], d[1], d[2]});
        if (lv.level < lo || lv.level > hi)
        {
          ++violations; // level outside its face bracket: not a valid crossing
          continue;
        }
        const double mx = 0.5 * (s.ax + s.bx);
        const double my = 0.5 * (s.ay + s.by);
        if (std::abs(baryDepthDouble(mesh, s.face, mx, my) - lv.level) > 1e-9)
        {
          ++violations; // the surface does not actually carry this level through the segment
        }
        ++checked;
      }
    }
    CHECK(violations == 0);
    std::printf("strip_pipeline_iso_bracket: chart levels=%zu segs_checked=%ld violations=%ld\n", levels.size(),
                checked, violations);
  }
}

// Zero fake extrema soundings on Inserted nodes (#115/#148): the emitted pit/bank dots come from the
// provenance-guarded strip scene and only ever sit on Original chart nodes.
LL_TEST(strip_pipeline_no_fake_extrema_on_inserted)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const StripSurface strip = buildStripSurface(chart);
  const Stage4Mesh stripMesh = buildMeshFromCdtInput(strip.input, mesh.quant, chart);
  REQUIRE(strip.originalNodeCount > 0);
  REQUIRE(static_cast<std::size_t>(strip.originalNodeCount) < stripMesh.tin.ct.mesh.vertices.size());

  const ExtremaCounts counts = extremaByOrigin(stripMesh, strip.originalNodeCount);
  std::printf("strip_pipeline_no_fake_extrema_on_inserted: extrema original=%zu inserted=%zu "
              "(inserted are skipped by the guard)\n",
              counts.original, counts.inserted);

  SceneProbe probe;
  ViewerOptions opts;
  opts.extremaSoundings = false; // base must not double-emit; strip scene re-emits guarded
  const ViewerData data = buildViewerData(mesh, TruthField{GridSpec{}}, opts, probe);
  emitStripScene(probe, stripMesh, strip.originalNodeCount, densifiedLevels(chart, DensifyParams{}));
  const DebugScene scene = probe.scene();
  std::size_t emitted = 0;
  for (const Primitive &prim : scene.prims)
  {
    if (prim.layer != "map/soundings-pits" && prim.layer != "map/soundings-banks")
    {
      continue;
    }
    emitted += prim.pts.size();
    for (const Vec3 &pt : prim.pts)
    {
      bool isOriginal = false;
      for (int i = 0; i < strip.originalNodeCount; ++i)
      {
        const Point &v = stripMesh.tin.ct.mesh.vertices[static_cast<std::size_t>(i)];
        if (stripMesh.quant.toWorldX(v.x) == pt[0] && stripMesh.quant.toWorldY(v.y) == pt[1] &&
            stripMesh.tin.depth[static_cast<std::size_t>(i)] == pt[2])
        {
          isOriginal = true;
        }
      }
      CHECK(isOriginal); // every emitted dot sits on a source chart node, never on a Steiner node
    }
  }
  CHECK(emitted == counts.original);
}

// Byte determinism end-to-end: two consecutive strip-pipeline runs produce byte-identical isobath
// content and byte-identical viewer scenes (the CLI contracts of `densify` and `viewer-export-chart`).
LL_TEST(strip_pipeline_byte_determinism)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const std::string scratch = LEADLINE_TEST_SCRATCH_DIR;
  const std::string jsPathA = scratch + "/strip_pipeline_scene_a.js";
  const std::string jsPathB = scratch + "/strip_pipeline_scene_b.js";
  std::string isoA;
  std::string isoB;

  for (int run = 0; run < 2; ++run)
  {
    const StripSurface strip = buildStripSurface(chart, spanningParams(), {});
    const Stage4Mesh stripMesh = buildMeshFromCdtInput(strip.input, mesh.quant, chart);
    const DensifyParams p;
    const std::vector<IsoLevel> isos = densifyAdaptive(strip.tin, chart.scaleX, p, densifiedLevels(chart, p));
    std::string &iso = run == 0 ? isoA : isoB;
    iso = isoBytes(isos);
    SceneProbe probe;
    ViewerOptions opts;
    opts.extremaSoundings = false;
    const ViewerData data = buildViewerData(mesh, TruthField{GridSpec{}}, opts, probe);
    emitStripScene(probe, stripMesh, strip.originalNodeCount, densifiedLevels(chart, p));
    writeProbeJs(probe.scene(), run == 0 ? jsPathA : jsPathB);
  }
  CHECK(isoA == isoB);
  std::string a;
  std::string b;
  REQUIRE(readFile(jsPathA, a));
  REQUIRE(readFile(jsPathB, b));
  CHECK(a == b);
  std::printf("strip_pipeline_byte_determinism: iso %zu bytes, scene %zu bytes identical across runs\n", isoA.size(),
              a.size());
  std::remove(jsPathA.c_str());
  std::remove(jsPathB.c_str());
}
