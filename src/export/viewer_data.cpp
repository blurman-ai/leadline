#include "export/viewer_data.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "contour_tin.h"
#include "dcel_ops.h"
#include "densify.h"
#include "depare_contour.h"
#include "export/classifier_scene.h"
#include "export/confidence_attributes.h"
#include "geomorph/bank_pit.h"
#include "geomorph/chart_forms.h"
#include "geomorph/confidence.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/contour_slope_line.h"
#include "geomorph/flow_direction.h"
#include "geomorph/skeleton.h"
#include "geomorph/slope.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "stage4_sampler.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

struct RefineCtx
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  const ConfidenceField &confidence;
  int k;
  const std::vector<int> &liftOf;     // base-face -> pit-lift index (thalweg), -1 if none
  const std::vector<BankLift> &lifts; // deep anchors (only !isBank — channel bed)
};

ViewerPt nodeWorld(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

// One grid vertex of face f with barycentric (l0,l1,l2): world position + sample both
// surfaces and confidence at the corresponding grid point.
ViewerVertex latticeVertex(const RefineCtx &c, int f, const std::array<ViewerPt, 3> &corner,
                           const std::array<double, 3> &l)
{
  const double wx = l[0] * corner[0][0] + l[1] * corner[1][0] + l[2] * corner[2][0];
  const double wy = l[0] * corner[0][1] + l[1] * corner[1][1] + l[2] * corner[2][1];
  const Point q = c.mesh.quant.toGrid(wx, wy);
  const double zn = baryDepth(c.mesh.tin, f, q);
  const double zg = geomorphDepthAt(c.mesh, c.wf, f, q);
  // Thalweg layer: naive + deflection to deep-anchor (reusing bankDomeAt — it is P1-naive-based). Leave naive
  // untouched.
  const int li = c.liftOf[static_cast<std::size_t>(f)];
  const double zt = li >= 0 ? bankDomeAt(c.mesh.tin, c.lifts[static_cast<std::size_t>(li)], q) : zn;
  const PlaceConfidence sure = c.confidence.at(c.mesh.tin, f, {static_cast<double>(q.x), static_cast<double>(q.y)}, zn);
  return ViewerVertex{wx, wy, zn, zg, zt, sure.value, sure.evidence};
}

// Sub-triangles of barycentric grid size k with nodes id[(i,j)].
void emitSubTris(int k, const std::vector<int> &id, ViewerData &data)
{
  const auto at = [&](int a, int b) { return id[static_cast<std::size_t>(a * (k + 1) + b)]; };
  for (int i = 0; i < k; ++i)
  {
    for (int j = 0; j < k - i; ++j)
    {
      data.tris.push_back({at(i, j), at(i + 1, j), at(i, j + 1)});
      if (i + j < k - 1)
      {
        data.tris.push_back({at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
      }
    }
  }
}

// Slope (world angle) and compass aspect of base face f, replicated to each
// sub-triangle [fromTri, end). faceSlope gives gradient in grid-units; the world gradient is per-axis
// (135) — dz/dx scales by scaleX, dz/dy by scaleY — otherwise slope ≈0 everywhere; aspect is
// scale-invariant. On the isotropic grids in use today this equals the old magnitude·scale.
void emitFaceSlope(const RefineCtx &c, int f, std::size_t fromTri, ViewerData &data)
{
  const FaceSlope fs = faceSlope(c.mesh.tin, f);
  const double gx = fs.dzdx * c.mesh.quant.scaleX();
  const double gy = fs.dzdy * c.mesh.quant.scaleY();
  const double worldGrad = std::sqrt(gx * gx + gy * gy);
  const double slopeDeg = std::atan(worldGrad) * 180.0 / kPi;
  for (std::size_t s = fromTri; s < data.tris.size(); ++s)
  {
    data.triSlopeDeg.push_back(slopeDeg);
    data.triAspectDeg.push_back(fs.aspect);
  }
}

void emitFaceConfidence(const RefineCtx &c, int f, std::size_t fromTri, ViewerData &data)
{
  for (std::size_t s = fromTri; s < data.tris.size(); ++s)
  {
    double x = 0.0;
    double y = 0.0;
    for (const int corner : data.tris[s])
    {
      x += data.surface[static_cast<std::size_t>(corner)].x / 3.0;
      y += data.surface[static_cast<std::size_t>(corner)].y / 3.0;
    }
    const Point q = c.mesh.quant.toGrid(x, y);
    const PlaceConfidence sure = c.confidence.at(c.mesh.tin, f, {static_cast<double>(q.x), static_cast<double>(q.y)},
                                                 baryDepth(c.mesh.tin, f, q));
    data.triConfidence.push_back(sure.value);
    data.triEvidence.push_back(static_cast<double>(sure.evidence));
  }
}

// Fill k×k grid of sub-vertices of face f into data.surface; id[] — their indices (for stitching triangles).
// Rendering sub-discretization only (show curved surface) — this is NOT point insertion.
void buildLattice(const RefineCtx &c, int f, const std::array<ViewerPt, 3> &corner, std::vector<int> &id,
                  ViewerData &data)
{
  const int k = c.k;
  for (int i = 0; i <= k; ++i)
  {
    for (int j = 0; j <= k - i; ++j)
    {
      id[static_cast<std::size_t>(i * (k + 1) + j)] = static_cast<int>(data.surface.size());
      const double l1 = static_cast<double>(i) / k;
      const double l2 = static_cast<double>(j) / k;
      data.surface.push_back(latticeVertex(c, f, corner, {1.0 - l1 - l2, l1, l2}));
    }
  }
}

// Subdivide face f into k×k sub-triangles; vertices/triangles appended to data.
void appendFace(const RefineCtx &c, int f, ViewerData &data)
{
  const Triangle &t = c.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = c.mesh.tin.ct.mesh.vertices;
  const std::array<ViewerPt, 3> corner = {nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.a)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.b)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.c)])};
  std::vector<int> id(static_cast<std::size_t>((c.k + 1) * (c.k + 1)), -1);
  buildLattice(c, f, corner, id, data);
  const std::size_t before = data.tris.size();
  emitSubTris(c.k, id, data);
  emitFaceSlope(c, f, before, data);
  emitFaceConfidence(c, f, before, data);
}

void collectEdges(const Stage4Mesh &mesh, ViewerData &data)
{
  const std::vector<Point> &verts = mesh.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < verts.size(); ++i)
  {
    data.tinNodes.push_back(nodeWorld(mesh.quant, verts[i]));
    data.tinNodeZ.push_back(mesh.tin.depth[i]);
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const int o = he[static_cast<std::size_t>(h)].origin;
    const int d = halfEdgeDest(mesh.dcel, h);
    if (he[static_cast<std::size_t>(h)].twin != -1 && o > d)
    {
      continue; // emit internal edge once (by smaller origin)
    }
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    data.edges.push_back({o, d, e.wall ? 2 : (e.constrained ? 1 : 0)});
  }
}

void collectContourSegments(const std::vector<Contour> &contours, const Quantizer &q, ViewerData &data)
{
  for (const Contour &c : contours)
  {
    for (const Segment &s : c.segments)
    {
      data.contours.push_back(
          {q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level, s.restored});
    }
  }
}

void collectSparse(const Stage4Mesh &mesh, ViewerData &data)
{
  const Quantizer &q = mesh.quant;
  collectContourSegments(mesh.chart.contours, q, data);
  collectContourSegments(restoreDepareIsobaths(mesh.chart).contours, q, data);
  for (const Sounding &s : mesh.chart.soundings)
  {
    data.soundings.push_back(
        {q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), s.depth, s.role == SoundingRole::NeatlineSupport});
  }
  for (const Wall &w : mesh.chart.walls)
  {
    std::vector<ViewerPt> line;
    for (const Point &p : w.line)
    {
      line.push_back(nodeWorld(q, p));
    }
    data.walls.push_back(std::move(line));
  }
}

void collectTruth(const TruthField &truth, int stride, ViewerData &data)
{
  GridSpec s = truth.spec();
  GridSpec out{0, 0, s.x0, s.y0, s.dx * stride, s.dy * stride};
  for (int j = 0; j < truth.ny(); j += stride)
  {
    out.ny += 1;
    int cols = 0;
    for (int i = 0; i < truth.nx(); i += stride)
    {
      data.truthZ.push_back(truth.at(i, j));
      cols += 1;
    }
    out.nx = cols;
  }
  data.truthSpec = out;
}

// Via probe channel (085): landmark at the deepest point. Do NOT duplicate TIN wireframe — edges
// of base CDT already go in layers TIN/edges+constrained+wall-edges (emitChartEdges).
void emitGeomorphProbe(Probe &probe, const ViewerData &data)
{
  if (data.surface.empty())
  {
    return;
  }
  std::size_t deep = 0;
  for (std::size_t i = 1; i < data.surface.size(); ++i)
  {
    deep = data.surface[i].zGeo > data.surface[deep].zGeo ? i : deep;
  }
  const ViewerVertex &v = data.surface[deep];
  const double span = std::max(data.bbox[1] - data.bbox[0], data.bbox[3] - data.bbox[2]);
  probe.landmark("deepest", Vec3{v.x, v.y, v.zGeo}, span * 0.15);
}

// One named surface as a separate layer (085: code adds named entities).
// which: 0=naive, 1=geomorph, 2=thalweg.
void emitOneSurface(Probe &probe, const ViewerData &d, const std::string &name, int which)
{
  Surface s;
  s.name = name;
  for (const ViewerVertex &v : d.surface)
  {
    s.verts.push_back({v.x, v.y});
    s.z.push_back(which == 0 ? v.zNaive : which == 2 ? v.zThal : v.zGeo);
    s.confidence.push_back(v.conf);
  }
  s.tris = d.tris;
  if (name == "surface/naive")
  {
    s.color = "#4cc3ff";
  }
  probe.addSurface(std::move(s));
}

// Source contours VIA probe (ingest stage). Contours already thinned at source (generalization 086,
// goes into CDT/naive) -> here just emit. Bright color — to not merge with surface skeleton.
void emitContours(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("ingest");
  std::vector<Vec3> cs;
  std::vector<Vec3> rs;
  for (const ViewerSeg &c : d.contours)
  {
    std::vector<Vec3> &dst = c.restored ? rs : cs;
    dst.push_back({c.ax, c.ay, c.level});
    dst.push_back({c.bx, c.by, c.level});
  }
  probe.addSegments(cs, Attr{"map/contours", "#ff5bd0", 0, ""});
  if (!rs.empty())
  {
    probe.addSegments(rs, Attr{"map/contours-restored", "#22d3ee", 0, ""});
  }
}

// Source soundings VIA probe (ingest stage).
void emitSoundings(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("ingest");
  std::vector<Vec3> carto, support;
  for (const ViewerSounding &v : d.soundings)
  {
    (v.support ? support : carto).push_back({v.x, v.y, v.depth});
  }
  probe.addPoints(carto, Attr{"map/soundings", "#dfe6ee", 2, ""});
  probe.addPoints(support, Attr{"map/soundings-support", "#6b7480", 1, ""}); // edge support (095): dimmer, own layer
}

// Synthetic soundings at EXTREMA of triangulation (as cartographer would place: in pits and on banks).
// CDT node is extremum if its depth is strictly deeper/shallower than ALL edge neighbors. Surface already
// generalized (contours thinned at source) -> same error as isobaths. Ingest stage.
std::vector<std::vector<int>> nodeAdjacency(const ViewerData &d)
{
  std::vector<std::vector<int>> adj(d.tinNodes.size());
  for (const ViewerEdge &e : d.edges)
  {
    adj[static_cast<std::size_t>(e.a)].push_back(e.b);
    adj[static_cast<std::size_t>(e.b)].push_back(e.a);
  }
  return adj;
}

// Strict extremum among edge neighbours: +1 pit (deeper than all), -1 bank (shallower than all).
int extremumKind(const ViewerData &d, std::size_t i, const std::vector<std::vector<int>> &adj)
{
  const double z = d.tinNodeZ[i];
  bool deepest = true, shallowest = true;
  for (int j : adj[i])
  {
    deepest = deepest && z > d.tinNodeZ[static_cast<std::size_t>(j)];
    shallowest = shallowest && z < d.tinNodeZ[static_cast<std::size_t>(j)];
  }
  return deepest ? 1 : shallowest ? -1 : 0;
}

void emitExtremaSoundings(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("ingest");
  const std::vector<std::vector<int>> adj = nodeAdjacency(d);
  std::vector<Vec3> pits, banks;
  for (std::size_t i = 0; i < d.tinNodes.size(); ++i)
  {
    if (adj[i].size() < 3 || (d.originalNodeCount >= 0 && static_cast<int>(i) >= d.originalNodeCount))
    {
      // boundary/dangling nodes are not extrema; Inserted Steiner nodes are never chart soundings
      // (#115/#148 provenance guard)
      continue;
    }
    const int kind = extremumKind(d, i, adj);
    if (kind == 0)
    {
      continue;
    }
    (kind > 0 ? pits : banks).push_back({d.tinNodes[i][0], d.tinNodes[i][1], d.tinNodeZ[i]});
  }
  probe.addPoints(pits, Attr{"map/soundings-pits", "#d946ef", 4, ""});
  probe.addPoints(banks, Attr{"map/soundings-banks", "#ffb300", 4, ""});
}

// Source walls VIA probe (ingest stage). At mid-depth.
void emitWalls(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("ingest");
  const double midZ = (d.bbox[4] + d.bbox[5]) / 2.0;
  const double quayZ = d.bbox[4];
  for (const std::vector<ViewerPt> &w : d.walls)
  {
    std::vector<Vec3> wp;
    std::vector<Vec3> quay;
    for (const ViewerPt &p : w)
    {
      wp.push_back({p[0], p[1], midZ});
      quay.push_back({p[0], p[1], quayZ});
    }
    probe.addPolyline(wp, Attr{"map/walls", "#e2483d", 0, ""});
    probe.addPolyline(quay, Attr{"map/quay", "#f7f7f7", 0, ""});
  }
}

// DEM as REGULAR GRID (compactly: z[] only, viewer triangulates itself). Empty for real charts.
void emitDemGrid(Probe &probe, const ViewerData &d)
{
  const GridSpec &g = d.truthSpec;
  if (g.nx < 2 || g.ny < 2)
  {
    return;
  }
  Grid grid;
  grid.name = "dem/true bottom";
  grid.nx = g.nx;
  grid.ny = g.ny;
  grid.x0 = g.x0;
  grid.y0 = g.y0;
  grid.dx = g.dx;
  grid.dy = g.dy;
  grid.z = d.truthZ; // row-major (j*nx + i)
  probe.addGrid(std::move(grid));
}

// Base CDT edges VIA probe, by type = own layer (cdt stage). type 0=normal/1=constrained/2=wall.
void emitChartEdges(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("cdt");
  const char *names[3] = {"TIN/edges", "TIN/constrained", "TIN/wall-edges"};
  const char *colors[3] = {"#7f8a99", "#e8a33d", "#e2483d"};
  for (int type = 0; type < 3; ++type)
  {
    std::vector<Vec3> seg;
    for (const ViewerEdge &e : d.edges)
    {
      if (e.type != type)
      {
        continue;
      }
      const ViewerPt &a = d.tinNodes[static_cast<std::size_t>(e.a)];
      const ViewerPt &b = d.tinNodes[static_cast<std::size_t>(e.b)];
      seg.push_back({a[0], a[1], d.tinNodeZ[static_cast<std::size_t>(e.a)]});
      seg.push_back({b[0], b[1], d.tinNodeZ[static_cast<std::size_t>(e.b)]});
    }
    probe.addSegments(seg, Attr{names[type], colors[type], 0, ""});
  }
}

// Teleport landmarks for each THALWEG (channel bottom = pit-lift, !isBank): dropdown "Fly here" -> to location.
// Point = centroid of anchor face, depth = bed target. Don't take banks (isBank).
void emitThalwegLandmarks(Probe &probe, const Stage4Mesh &mesh, const std::vector<BankLift> &lifts,
                          const std::array<double, 6> &bbox)
{
  const double r = std::max(bbox[1] - bbox[0], bbox[3] - bbox[2]) * 0.12;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int n = 0;
  for (const BankLift &l : lifts)
  {
    if (l.isBank)
    {
      continue;
    }
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(l.face)];
    const ViewerPt a = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.a)]);
    const ViewerPt b = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.b)]);
    const ViewerPt c = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.c)]);
    const Vec3 at{(a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, l.target};
    probe.landmark("thalweg #" + std::to_string(++n), at, r);
  }
}

void computeBbox(ViewerData &data)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (const ViewerVertex &v : data.surface)
  {
    b[0] = std::min(b[0], v.x);
    b[1] = std::max(b[1], v.x);
    b[2] = std::min(b[2], v.y);
    b[3] = std::max(b[3], v.y);
    b[4] = std::min({b[4], v.zNaive, v.zGeo, v.zThal});
    b[5] = std::max({b[5], v.zNaive, v.zGeo, v.zThal});
  }
  data.bbox = b;
}

// liftOf[face] = index of pit (channel bottom) for thalweg layer; banks excluded (separate layer later).
std::vector<int> buildPitLiftOf(const std::vector<BankLift> &lifts, std::size_t nTris)
{
  std::vector<int> liftOf(nTris, -1);
  for (std::size_t i = 0; i < lifts.size(); ++i)
  {
    if (!lifts[i].isBank)
    {
      liftOf[static_cast<std::size_t>(lifts[i].face)] = static_cast<int>(i);
    }
  }
  return liftOf;
}

void addVerticalWallFaces(Probe &probe, const ViewerData &d)
{
  std::vector<Vec3> faces;
  const double z0 = d.bbox[4];
  const double z1 = d.bbox[5];
  for (const std::vector<ViewerPt> &wall : d.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.size(); ++i)
    {
      const ViewerPt &a = wall[i];
      const ViewerPt &b = wall[i + 1];
      const Vec3 a0{a[0], a[1], z0};
      const Vec3 b0{b[0], b[1], z0};
      const Vec3 a1{a[0], a[1], z1};
      const Vec3 b1{b[0], b[1], z1};
      faces.insert(faces.end(), {a0, b0, a1, b0, b1, a1});
    }
  }
  probe.addFaces(faces, Attr{"classification/Wall", "#f7f7f7", 0, ""});
}

// Collect ViewerData (mesh k×k + chart + truth), emit NOTHING to probe. Common base for base and phases.
ViewerData computeViewerData(const Stage4Mesh &mesh, const TruthField &truth, int k, int truthStride,
                             const std::vector<BankLift> &lifts)
{
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<int> liftOf = buildPitLiftOf(lifts, mesh.tin.ct.mesh.triangles.size());
  const ConfidenceField confidence(mesh.chart);
  const RefineCtx ctx{mesh, wf, confidence, std::max(1, k), liftOf, lifts};
  ViewerData data;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    appendFace(ctx, f, data);
  }
  collectEdges(mesh, data);
  collectSparse(mesh, data);
  collectTruth(truth, std::max(1, truthStride), data);
  computeBbox(data);
  return data;
}

} // namespace

ViewerData buildViewerData(const Stage4Mesh &mesh, const ChartForms &forms, const TruthField &truth,
                           const ViewerOptions &opts, Probe &probe)
{
  // BASE: source DEM (grid) + contours + naive. Without upscale — emitUpscaleScene adds it if called.
  ViewerData data =
      computeViewerData(mesh, truth, 1, opts.truthStride, forms.lifts); // naive is linear -> k=1 (original grid)
  // ingest (before geomorph): dem-grid + contours + soundings — via API
  emitDemGrid(probe, data);
  emitContours(probe, data); // contours already thinned + corner-smoothed at source (generalization 086)
  emitSoundings(probe, data);
  if (opts.extremaSoundings)
  {
    emitExtremaSoundings(probe, data); // synth soundings at pits/banks (triangulation extrema)
  }
  emitWalls(probe, data);                          // walls — source (ingest), needed to see isobath relative to wall
  emitOneSurface(probe, data, "surface/naive", 0); // naive adds its surface
  return data;
}

void emitUpscaleScene(const Stage4Mesh &mesh, const ChartForms &forms, const TruthField &truth, Probe &probe,
                      bool includeLabSurfaces)
{
  // UPSCALE PHASE (optional): didn't call it — it simply doesn't exist, base works alone. Geomorph/thalweg
  // surfaces (on dense grid) + soundings/walls/edges + landmarks.
  const ViewerData d = computeViewerData(mesh, truth, 4, 1, forms.lifts);
  if (includeLabSurfaces)
  {
    emitOneSurface(probe, d, "surface/geomorph (lab)", 1);
    emitOneSurface(probe, d, "surface/thalweg (lab)", 2);
  }
  emitChartEdges(probe, d);
  emitClassifierScene(probe, mesh);
  addVerticalWallFaces(probe, d);
  {
    const StageScope geo = probe.stage("geomorph");
    emitGeomorphProbe(probe, d);
  }
  emitThalwegLandmarks(probe, mesh, forms.lifts, d.bbox);
}

void emitRawContours(Probe &probe, const Stage4Mesh &raw)
{
  const StageScope s = probe.stage("ingest");
  const Quantizer &q = raw.quant;
  std::vector<Vec3> cs;
  for (const Contour &c : raw.chart.contours)
  {
    for (const Segment &seg : c.segments)
    {
      cs.push_back({q.toWorldX(seg.a.x), q.toWorldY(seg.a.y), c.level});
      cs.push_back({q.toWorldX(seg.b.x), q.toWorldY(seg.b.y), c.level});
    }
  }
  probe.addSegments(cs, Attr{"map/contours-raw", "#6b8aa0", 0, ""}); // dim steel-blue under bright kept subset
}

namespace
{

// Grid (double) → world Vec3 at depth `level`. The grid↔world map is linear, so it applies to the
// fractional match points too (toWorld(0) is the intercept, toWorld(1)-toWorld(0) the step).
Vec3 corrWorld(const Quantizer &q, const std::array<double, 2> &g, double level)
{
  return {q.toWorldX(0) + g[0] * (q.toWorldX(1) - q.toWorldX(0)),
          q.toWorldY(0) + g[1] * (q.toWorldY(1) - q.toWorldY(0)), level};
}

struct CorrStyle
{
  CorrMethod method;
  const char *layer;
  const char *color;
};

void emitCorrMethod(Probe &probe, const ContourGraph &graph, const Quantizer &q, const CorrStyle &style)
{
  std::vector<Vec3> segs, miss;
  for (std::size_t i = 0; i + 1 < graph.levels.size(); ++i)
  {
    for (const Corr &c : correspond(graph, graph.levels[i], graph.levels[i + 1], style.method))
    {
      if (c.valid)
      {
        segs.push_back(corrWorld(q, c.from, c.fromLevel));
        segs.push_back(corrWorld(q, c.to, c.toLevel));
      }
      else
      {
        miss.push_back(corrWorld(q, c.from, c.fromLevel));
      }
    }
  }
  if (!segs.empty())
  {
    probe.addSegments(segs, Attr{style.layer, style.color, 0, ""});
  }
  if (style.method == CorrMethod::NormalRay && !miss.empty())
  {
    probe.addPoints(miss, Attr{"corr/ray-miss", "#ff3b30", 0, ""});
  }
}

} // namespace

void emitCorrespondence(Probe &probe, const Stage4Mesh &mesh)
{
  const StageScope s = probe.stage("correspondence");
  const ContourGraph graph = buildContourGraph(mesh.chart);
  emitCorrMethod(probe, graph, mesh.quant, {CorrMethod::Nearest, "corr/nearest", "#ffd24a"});
  emitCorrMethod(probe, graph, mesh.quant, {CorrMethod::NormalRay, "corr/normal-ray", "#4ad2ff"});
  emitCorrMethod(probe, graph, mesh.quant, {CorrMethod::Mutual, "corr/mutual", "#ff6bd2"});
}

namespace
{

// Steepest non-flat face incident to vertex vi — the start face for a downhill trace; -1 if none.
int steepestIncidentFace(const TinField &tin, const Dcel &dcel, int vi)
{
  int best = -1;
  double bestSlope = 0.0;
  for (std::size_t he = 0; he < dcel.halfEdges.size(); ++he)
  {
    if (dcel.halfEdges[he].origin != vi)
    {
      continue;
    }
    const FaceFlow ff = faceFlowDirection(tin, static_cast<int>(he / 3));
    if (!ff.isFlat && ff.slope > bestSlope)
    {
      bestSlope = ff.slope;
      best = static_cast<int>(he / 3);
    }
  }
  return best;
}

// The deeper ladder neighbour of `level` (slope-lines descend); -1e30 if `level` is the deepest rung.
double deeperNeighbor(const ContourGraph &g, double level)
{
  for (double v : neighborLevels(g, level))
  {
    if (v > level)
    {
      return v;
    }
  }
  return -1e30;
}

// Append a slope-line polyline as world segments; depth lerps level→deeper along the chain.
void appendSlopeSegs(std::vector<Vec3> &segs, const std::vector<Point> &pts, const Quantizer &q, double level,
                     double deeper)
{
  const std::size_t n = pts.size();
  for (std::size_t i = 0; i + 1 < n; ++i)
  {
    const double z0 = level + (deeper - level) * (static_cast<double>(i) / static_cast<double>(n - 1));
    const double z1 = level + (deeper - level) * (static_cast<double>(i + 1) / static_cast<double>(n - 1));
    segs.push_back(corrWorld(q, {static_cast<double>(pts[i].x), static_cast<double>(pts[i].y)}, z0));
    segs.push_back(corrWorld(q, {static_cast<double>(pts[i + 1].x), static_cast<double>(pts[i + 1].y)}, z1));
  }
}

// Trace a slope-line from contour vertex p toward `deeper`; empty pts if p is not a seedable node.
SlopeLine slopeLineFromVertex(const TinField &tin, const Dcel &dcel,
                              const std::map<std::pair<std::int64_t, std::int64_t>, int> &vidx, Point p, double deeper)
{
  const auto it = vidx.find({p.x, p.y});
  if (it == vidx.end())
  {
    return SlopeLine{{}, SlopeLineEnd::Barrier};
  }
  const int f = steepestIncidentFace(tin, dcel, it->second);
  if (f < 0)
  {
    return SlopeLine{{}, SlopeLineEnd::Barrier}; // vertex ringed only by flat faces — no downhill start
  }
  return traceSlopeLine(tin, dcel, f, p, deeper);
}

void emitSegLayer(Probe &probe, const std::vector<Vec3> &segs, const char *layer, const char *color)
{
  if (!segs.empty())
  {
    probe.addSegments(segs, Attr{layer, color, 0, ""});
  }
}

} // namespace

void emitSlopeLines(Probe &probe, const Stage4Mesh &mesh)
{
  const StageScope s = probe.stage("correspondence");
  const ContourGraph g = buildContourGraph(mesh.chart);
  const Dcel dcel = buildDcel(mesh.tin.ct);
  const std::map<std::pair<std::int64_t, std::int64_t>, int> vidx = vertexIndex(dcel);
  std::vector<Vec3> arrived, stalled;
  for (const ContourLine &line : g.lines)
  {
    const double deeper = deeperNeighbor(g, line.level);
    if (deeper < -1e29)
    {
      continue; // deepest rung has no deeper contour to descend to
    }
    for (const Point &p : line.pts)
    {
      const SlopeLine sl = slopeLineFromVertex(mesh.tin, dcel, vidx, p, deeper);
      if (sl.pts.size() >= 2)
      {
        appendSlopeSegs(sl.end == SlopeLineEnd::Arrived ? arrived : stalled, sl.pts, mesh.quant, line.level, deeper);
      }
    }
  }
  emitSegLayer(probe, arrived, "slopeline/arrived", "#38d16a"); // reached the deeper isobath
  emitSegLayer(probe, stalled, "slopeline/stalled", "#8a8f98"); // barriered on flat/pit/valley first
}

void emitThalweg(Probe &probe, const Stage4Mesh &mesh)
{
  const StageScope s = probe.stage("thalweg");
  constexpr double kMinLenM = 20.0; // world meters — the skeleton_gate defaults
  constexpr double kTolM = 2.0;
  const std::vector<AxisSegment> pruned =
      pruneSkeletonComponents(thalwegFromChart(mesh.chart), kMinLenM * mesh.chart.scaleX);
  int hint = 0;
  std::vector<Vec3> segs;
  for (const std::vector<Point> &poly : skeletonPolylines(pruned, kTolM * mesh.chart.scaleX))
  {
    for (std::size_t i = 0; i + 1 < poly.size(); ++i)
    {
      const int f0 = locateFace(mesh.dcel, poly[i], hint);
      hint = f0 >= 0 ? f0 : hint;
      const int f1 = locateFace(mesh.dcel, poly[i + 1], hint);
      hint = f1 >= 0 ? f1 : hint;
      if (f0 < 0 || f1 < 0)
      {
        continue; // axis endpoint outside the product hull (rare): skip the segment, don't guess z
      }
      segs.push_back(corrWorld(mesh.quant, {static_cast<double>(poly[i].x), static_cast<double>(poly[i].y)},
                               baryDepth(mesh.tin, f0, poly[i])));
      segs.push_back(corrWorld(mesh.quant, {static_cast<double>(poly[i + 1].x), static_cast<double>(poly[i + 1].y)},
                               baryDepth(mesh.tin, f1, poly[i + 1])));
    }
  }
  emitSegLayer(probe, segs, "thalweg/scaffold", "#ff5533");
}
// "surface/strip-tin (lab)": true vertices (N_orig + N_ins) and relaxed P1 depths of the registry strip
// SurfaceBuild supplied here. The exporter copies that object's TIN; it does not rebuild or re-solve it.
void emitStripTin(Probe &probe, const SurfaceBuild &surface, const SparseChart &chart, const Quantizer &quant)
{
  Surface tin;
  tin.name = "surface/strip-tin (lab)";
  const TinField &field = surface.tin;
  const std::vector<Point> &verts = field.ct.mesh.vertices;
  tin.verts.reserve(verts.size());
  tin.z.reserve(verts.size());
  for (std::size_t i = 0; i < verts.size(); ++i)
  {
    tin.verts.push_back({quant.toWorldX(verts[i].x), quant.toWorldY(verts[i].y)});
    tin.z.push_back(field.depth[i]);
  }
  tin.tris.reserve(field.ct.mesh.triangles.size());
  for (const Triangle &t : field.ct.mesh.triangles)
  {
    tin.tris.push_back({t.a, t.b, t.c});
  }
  setConfidence(tin, ConfidenceField(chart).layer(field, chart.land));
  probe.addSurface(std::move(tin));
}

// "contours/strip-densified": the exact isobaths carried by the same registry SurfaceBuild — already
// adaptive/uniform according to product params and already land-masked. Never re-slice them here.
void emitStripContours(Probe &probe, const std::vector<IsoLevel> &isobaths, const Quantizer &quant)
{
  std::vector<Vec3> segs;
  for (const IsoLevel &lv : isobaths)
  {
    for (const IsoSeg &sg : lv.segs)
    {
      segs.push_back(corrWorld(quant, {sg.ax, sg.ay}, lv.level));
      segs.push_back(corrWorld(quant, {sg.bx, sg.by}, lv.level));
    }
  }
  probe.addSegments(segs, Attr{"contours/strip-densified", "#38d996", 1, ""});
}

// Extrema soundings from the strip TIN's nodes, provenance-guarded (#115): only Original chart nodes
// may be drawn; the guard runs through a lightweight ViewerData carrier.
void emitGuardedExtrema(Probe &probe, const TinField &tin, const Quantizer &quant, int originalNodeCount)
{
  const std::vector<Point> &verts = tin.ct.mesh.vertices;
  ViewerData d;
  d.tinNodes.reserve(verts.size());
  d.tinNodeZ = tin.depth;
  d.originalNodeCount = originalNodeCount;
  for (const Point &p : verts)
  {
    d.tinNodes.push_back({quant.toWorldX(p.x), quant.toWorldY(p.y)});
  }
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      d.edges.push_back({e[0], e[1], 0});
    }
  }
  emitExtremaSoundings(probe, d);
}

void emitStripScene(Probe &probe, const SurfaceBuild &surface, const SparseChart &chart, const Quantizer &quant)
{
  emitStripTin(probe, surface, chart, quant);
  emitStripContours(probe, surface.isobaths, quant);
  emitGuardedExtrema(probe, surface.tin, quant, surface.originalNodeCount);
}

} // namespace leadline
