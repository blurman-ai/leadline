#include <array>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

#include "cli/probe_scene_utils.h"
#include "debug/probe.h"
#include "export/probe_json.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/hormann_profile.h"
#include "point.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

namespace leadline::cli
{
namespace
{

// Optional "--z p1|geo|hss|case1" flag: the depth the point is inserted WITH. Default P1 (= naive, so
// the surface does not move). geo/hss/case1 insert the estimator's depth so surface/after bends.
leadline::ZRule insertRuleFromArgv(int argc, char **argv)
{
  for (int i = 3; i + 1 < argc; ++i)
  {
    if (std::string(argv[i]) != "--z")
    {
      continue;
    }
    const std::string r = argv[i + 1];
    if (r == "geo")
    {
      return leadline::ZRule::Geo;
    }
    if (r == "hss")
    {
      return leadline::ZRule::Hss;
    }
    if (r == "case1")
    {
      return leadline::ZRule::Case1;
    }
  }
  return leadline::ZRule::P1;
}
// The insertion the scene compares: ONE point at the SAME pick, taken at two heights — the z-rule is
// the only difference between them (author 2026-07-17: "определить высоту и вставить одну точку").
// All three surfaces are TINs: before N nodes, each after N+1. The estimator's dense k=4 field is a
// DIFFERENT object and deliberately not drawn here — see docs/VIEWER.md "product vs field".
struct InsertPair
{
  const leadline::InsertOutcome &naive;  // TIN after inserting at z = naive (P1)
  const leadline::InsertOutcome &geo;    // TIN after inserting at z = geo
  const leadline::InsertOutcome &chosen; // the --z rule's own outcome: insert marker + TIN/after
};

// Assemble the viewer scene for one probe insertion: chart map, the before TIN and BOTH after TINs
// (naive-height vs geo-height, flat-tinted so the overlapping sheets are told apart — author
// 2026-07-17), TIN edges, the held-out truth DEM as its own grid layer (author 2026-07-12; reference
// only, never pipeline input — CLAUDE.md §2), and the inserted point + its landmark.
void emitInsertScene(leadline::SceneProbe &probe, const leadline::LabScene &sc, const InsertPair &outs,
                     leadline::Point q)
{
  using namespace leadline;
  emitChartMap(probe, sc.mesh);
  Surface before = meshNaiveSurface(sc.mesh, "surface/before");
  before.color = "#9aa7b0"; // gray: the source TIN, nothing inserted
  Surface afterNaive = meshNaiveSurface(outs.naive.after, "surface/after z=naive");
  afterNaive.color = "#5b8aa0"; // steel
  Surface afterGeo = meshNaiveSurface(outs.geo.after, "surface/after z=geo");
  afterGeo.color = "#ffa000"; // amber: matches the why/geo marker
  probe.addSurface(std::move(before));
  probe.addSurface(std::move(afterNaive));
  probe.addSurface(std::move(afterGeo));
  emitMeshEdges(probe, sc.mesh, "TIN/before", "#5b8aa0");
  emitMeshEdges(probe, outs.chosen.after, "TIN/after", "#ff8a3d");
  probe.addGrid(buildTruthDemGrid(sc.truth, 3));
  const double wx = sc.mesh.quant.toWorldX(q.x);
  const double wy = sc.mesh.quant.toWorldY(q.y);
  // The z MUST be on the marker: the rule is a CLI flag defaulting to p1, so the inserted point lands
  // on NAIVE unless --z says otherwise, and an unlabelled dot invites reading it as the geo one.
  char lblIns[48];
  std::snprintf(lblIns, sizeof(lblIns), "inserted %.2f (--z rule)", outs.chosen.zInserted);
  probe.addPoints(std::vector<Vec3>{{wx, wy, outs.chosen.zInserted}}, Attr{"insert/point", "#ff2020", 10, lblIns});
  probe.landmark("inserted", {wx, wy, outs.chosen.zInserted}, 120.0);
}

// The estimator's OWN support stencil at q, split by land/water (#130). Same kRingNodes call with the
// same params aniso_estimator.cpp's vertexCorrection makes — the drawn support IS the fitted support,
// not a lookalike. A node with depth <= 0 is land: it is above datum, and it has no business
// supporting a water fit.
void emitStencilSupport(leadline::SceneProbe &probe, const leadline::ProbeEnv &env, const leadline::AnisoTrace &tr)
{
  using namespace leadline;
  std::vector<Vec3> water;
  std::vector<Vec3> land;
  for (const CornerTrace &c : tr.corner)
  {
    if (c.vertex < 0)
    {
      continue; // corner contributed nothing (coh==0): the estimator never built a stencil for it
    }
    const std::array<int, 3> seeds = {c.vertex, c.vertex, c.vertex};
    for (const int v : kRingNodes(env.mesh.af, env.mesh.dcel, seeds, env.mesh.af.params.kRing, /*blockWalls=*/true))
    {
      const Point &p = env.mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
      const double z = env.mesh.tin.depth[static_cast<std::size_t>(v)];
      (z <= 0.0 ? land : water).push_back({env.mesh.quant.toWorldX(p.x), env.mesh.quant.toWorldY(p.y), z});
    }
  }
  probe.addPoints(water, Attr{"why/stencil water", "#3a9ad9", 5, ""});
  probe.addPoints(land, Attr{"why/stencil LAND", "#ff00ff", 11, "land node in a water fit (#130)"});
}

// WHY the geomorph read sits where it does (#125/#130): the three depths at q stacked at the same
// (x,y) — truth (what we want), naive (P1 baseline), geo (production Stage-4 read) — so the vertical
// gap between them IS the error, readable by eye; plus the support the estimator actually fitted.
// On v2's Dean nearshore the "stencil LAND" layer is non-empty and that is the #130 defect made
// visible; where it is empty, geo's error has some other cause and this view says so honestly.
void emitWhyGeo(leadline::SceneProbe &probe, const leadline::ProbeEnv &env, int face, leadline::Point q)
{
  using namespace leadline;
  const ProbeContext ctx = probeContext(env, face, q);
  const double geo = zByRule(env, ZRule::Geo, face, q);
  const double wx = env.mesh.quant.toWorldX(q.x);
  const double wy = env.mesh.quant.toWorldY(q.y);
  char lblNaive[64];
  char lblGeo[64];
  std::snprintf(lblNaive, sizeof(lblNaive), "naive %.2f (err %+.2f)", ctx.trace.naive, ctx.trace.naive - ctx.zTruth);
  std::snprintf(lblGeo, sizeof(lblGeo), "geo %.2f (err %+.2f)", geo, geo - ctx.zTruth);
  char lblTruth[48];
  std::snprintf(lblTruth, sizeof(lblTruth), "TRUTH %.2f", ctx.zTruth);
  probe.addPoints(std::vector<Vec3>{{wx, wy, ctx.zTruth}}, Attr{"why/truth", "#00e05a", 12, lblTruth});
  probe.addPoints(std::vector<Vec3>{{wx, wy, ctx.trace.naive}}, Attr{"why/naive (P1)", "#d0d0d0", 12, lblNaive});
  // Amber, NOT the red insert/point uses: with the default --z p1 the inserted marker sits at NAIVE,
  // and a second red dot there reads as "geo" when it is not (author caught this in the viewer).
  probe.addPoints(std::vector<Vec3>{{wx, wy, geo}}, Attr{"why/geo", "#ffa000", 12, lblGeo});
  emitStencilSupport(probe, env, ctx.trace);
}

// Pick from argv: explicit "<WX> <WY>" (argv[4],[5] not a flag) -> pickAtWorld, else the production
// worst-face pick. face<0 marks failure (outside hull / on a node / nothing inserted).
leadline::PointPick resolveInsertPick(const leadline::Stage4Mesh &mesh, int argc, char **argv)
{
  const bool haveXY = argc > 5 && argv[4][0] != '-';
  return haveXY ? leadline::pickAtWorld(mesh, std::atof(argv[4]), std::atof(argv[5]))
                : leadline::pickNextProduction(mesh);
}

int runViewerInsert(int argc, char **argv)
{
  using namespace leadline;
  const std::string scene = argc > 3 ? argv[3] : "v2";
  LabScene sc = buildLabScene(scene);
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const PointPick pick = resolveInsertPick(sc.mesh, argc, argv);
  if (pick.face < 0)
  {
    std::fprintf(stderr, "viewer-export-insert: pick failed (outside hull / on a node)\n");
    return 3;
  }
  // The SAME pick inserted at both heights — that pair IS the comparison the scene exists for; --z
  // only selects which of them the marker/TIL-after call out (and lets hss/case1 have their own).
  const ZRule rule = insertRuleFromArgv(argc, argv);
  const InsertOutcome outNaive = insertProbe(env, pick, ZRule::P1, 0.0, 1e6);
  const InsertOutcome outGeo = insertProbe(env, pick, ZRule::Geo, 0.0, 1e6);
  const InsertOutcome outRule = insertProbe(env, pick, rule, 0.0, 1e6);
  SceneProbe probe;
  const StageScope s = probe.stage("insert");
  emitInsertScene(probe, sc, InsertPair{outNaive, outGeo, outRule}, pick.q);
  emitWhyGeo(probe, env, pick.face, pick.q);
  writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
  std::printf("viewer-export-insert: scene=%s inserted z=%.2f (naive %.2f, geo %.2f) nodes %zu->%zu -> %s\n",
              scene.c_str(), outRule.zInserted, outNaive.zInserted, outGeo.zInserted,
              sc.mesh.tin.ct.mesh.vertices.size(), outRule.after.tin.ct.mesh.vertices.size(), argv[2]);
  return 0;
}

} // namespace

int cmdViewerExportInsert(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export-insert: usage: viewer-export-insert <outdir> [v1|v2] [WX WY] [--z "
                         "p1|geo|hss|case1]\n");
    return 2;
  }
  try
  {
    return runViewerInsert(argc, argv);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-insert: %s\n", e.what());
    return 3;
  }
}

} // namespace leadline::cli
