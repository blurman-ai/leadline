#include "export/tension_recompute.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <stdexcept>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "contour_tin.h"
#include "densify.h"
#include "depare_contour.h"
#include "export/confidence_attributes.h"
#include "export/probe_json.h"
#include "export/quay_skin.h"
#include "geomorph/confidence.h"
#include "grid.h"
#include "interpolate/curved_tin.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "predicates.h"
#include "stage4.h"
#include "validate/holdout.h"
#include "validate/line_deviation.h"

namespace leadline
{
namespace
{

struct GridBox
{
  bool valid = true;
  std::int64_t x0 = 0;
  std::int64_t y0 = 0;
  std::int64_t x1 = 0;
  std::int64_t y1 = 0;
};

std::int64_t clampGridCoord(double v)
{
  if (v < -static_cast<double>(kGridMax))
    return -kGridMax;
  if (v > static_cast<double>(kGridMax))
    return kGridMax;
  return static_cast<std::int64_t>(v);
}

GridBox makeGridBox(const Quantizer &q, const std::array<double, 4> &box)
{
  // Convert once, outward by one grid cell: cropping only SELECTS whole original segments, never clips
  // them, so a conservative integer box cannot manufacture a hole from a floating conversion boundary.
  const double x0 = std::floor((box[0] - q.originX()) * q.scaleX()) - 1.0;
  const double y0 = std::floor((box[1] - q.originY()) * q.scaleY()) - 1.0;
  const double x1 = std::ceil((box[2] - q.originX()) * q.scaleX()) + 1.0;
  const double y1 = std::ceil((box[3] - q.originY()) * q.scaleY()) + 1.0;
  const double g = static_cast<double>(kGridMax);
  const bool valid = x1 >= -g && x0 <= g && y1 >= -g && y0 <= g;
  return GridBox{valid, clampGridCoord(x0), clampGridCoord(y0), clampGridCoord(x1), clampGridCoord(y1)};
}

bool inGridBox(const Point &p, const GridBox &box)
{
  return box.valid && p.x >= box.x0 && p.x <= box.x1 && p.y >= box.y0 && p.y <= box.y1;
}

bool onSegment(const Point &a, const Point &b, const Point &p)
{
  return p.x >= std::min(a.x, b.x) && p.x <= std::max(a.x, b.x) && p.y >= std::min(a.y, b.y) &&
         p.y <= std::max(a.y, b.y);
}

bool collinearOnSegment(int orient, const Point &a, const Point &b, const Point &p)
{
  return orient == 0 && onSegment(a, b, p);
}

bool segmentsIntersect(const Point &a, const Point &b, const Point &c, const Point &d)
{
  if (segProperlyCross(a, b, c, d))
    return true;
  const int o1 = orient2d(a, b, c);
  const int o2 = orient2d(a, b, d);
  const int o3 = orient2d(c, d, a);
  const int o4 = orient2d(c, d, b);
  return collinearOnSegment(o1, a, b, c) || collinearOnSegment(o2, a, b, d) || collinearOnSegment(o3, c, d, a) ||
         collinearOnSegment(o4, c, d, b);
}

bool segHitsBox(const Segment &s, const GridBox &box)
{
  if (!box.valid)
    return false;
  if (inGridBox(s.a, box) || inGridBox(s.b, box))
    return true;
  if (std::max(s.a.x, s.b.x) < box.x0 || std::min(s.a.x, s.b.x) > box.x1 || std::max(s.a.y, s.b.y) < box.y0 ||
      std::min(s.a.y, s.b.y) > box.y1)
    return false;
  const Point p00{box.x0, box.y0};
  const Point p10{box.x1, box.y0};
  const Point p11{box.x1, box.y1};
  const Point p01{box.x0, box.y1};
  return segmentsIntersect(s.a, s.b, p00, p10) || segmentsIntersect(s.a, s.b, p10, p11) ||
         segmentsIntersect(s.a, s.b, p11, p01) || segmentsIntersect(s.a, s.b, p01, p00);
}

void cropContours(const SparseChart &src, const GridBox &box, SparseChart &dst)
{
  for (const Contour &c : src.contours)
  {
    Contour kept;
    kept.level = c.level;
    for (const Segment &s : c.segments)
    {
      if (segHitsBox(s, box))
        kept.segments.push_back(s);
    }
    if (!kept.segments.empty())
      dst.contours.push_back(std::move(kept));
  }
}

void flushWall(Wall &cur, SparseChart &dst)
{
  if (cur.line.size() >= 2)
    dst.walls.push_back(std::move(cur));
  cur.line.clear();
}

void cropWalls(const SparseChart &src, const GridBox &box, SparseChart &dst)
{
  for (const Wall &w : src.walls)
  {
    Wall cur;
    cur.type = w.type;
    cur.drySideHeightM = w.drySideHeightM;
    for (std::size_t i = 1; i < w.line.size(); ++i)
    {
      const Segment s{w.line[i - 1], w.line[i]};
      if (!segHitsBox(s, box))
      {
        flushWall(cur, dst);
        continue;
      }
      if (cur.line.empty())
        cur.line.push_back(s.a);
      else if (cur.line.back() != s.a)
      {
        flushWall(cur, dst);
        cur.line.push_back(s.a);
      }
      if (cur.line.back() != s.b)
        cur.line.push_back(s.b);
    }
    flushWall(cur, dst);
  }
}

void cropPolygons(const SparseChart &src, const GridBox &box, SparseChart &dst)
{
  for (const DeparePolygon &dp : src.depare)
  {
    const bool any =
        std::any_of(dp.boundary.begin(), dp.boundary.end(), [&](const Segment &s) { return segHitsBox(s, box); });
    if (any)
      dst.depare.push_back(dp);
  }
  for (const LandArea &la : src.land)
  {
    const bool any =
        std::any_of(la.boundary.begin(), la.boundary.end(), [&](const Segment &s) { return segHitsBox(s, box); });
    if (any)
      dst.land.push_back(la);
  }
}

std::vector<Segment> isoToSegments(const IsoLevel &iso)
{
  std::vector<Segment> out;
  out.reserve(iso.segs.size());
  for (const IsoSeg &s : iso.segs)
  {
    const Point a{static_cast<std::int64_t>(std::llround(s.ax)), static_cast<std::int64_t>(std::llround(s.ay))};
    const Point b{static_cast<std::int64_t>(std::llround(s.bx)), static_cast<std::int64_t>(std::llround(s.by))};
    if (a.x != b.x || a.y != b.y)
      out.push_back(Segment{a, b});
  }
  return out;
}

void pickBracketSegments(const SparseChart &chart, double holdout, std::vector<Segment> &shallow,
                         std::vector<Segment> &deep)
{
  double l1 = -1.0;
  double l2 = -1.0;
  for (const Contour &c : chart.contours)
  {
    if (c.level < holdout && c.level > l1)
      l1 = c.level;
    if (c.level > holdout && (l2 < 0.0 || c.level < l2))
      l2 = c.level;
  }
  for (const Contour &c : chart.contours)
  {
    if (l1 >= 0.0 && std::abs(c.level - l1) < 1e-6)
      shallow.insert(shallow.end(), c.segments.begin(), c.segments.end());
    if (l2 >= 0.0 && std::abs(c.level - l2) < 1e-6)
      deep.insert(deep.end(), c.segments.begin(), c.segments.end());
  }
}

Surface tinToProbeSurface(const std::string &name, const TinField &tin, const Quantizer &q, const std::string &color)
{
  Surface s;
  s.name = name;
  s.stage = "tension";
  s.color = color;
  s.verts.reserve(tin.ct.mesh.vertices.size());
  for (const Point &p : tin.ct.mesh.vertices)
    s.verts.push_back(Vec2{q.toWorldX(p.x), q.toWorldY(p.y)});
  s.tris.reserve(tin.ct.mesh.triangles.size());
  for (const Triangle &t : tin.ct.mesh.triangles)
    s.tris.push_back({t.a, t.b, t.c});
  s.z = tin.depth;
  return s;
}

void emitProductSurfaces(SceneProbe &probe, const TensionRecomputeSession::CachedScene &c,
                         const TensionSurfaceResult &res, const ConfidenceField &confidence)
{
  const Quantizer &q = c.naiveMesh->quant;
  const std::vector<bool> land = isobathFaceMask(res.tin, c.workChart);
  TinField drawn = drawTin(res.tin, {.undrawn = &land}).tin;
  addQuaySkin(drawn);
  Surface tensionSurface = tinToProbeSurface("tension/live", drawn, q, "");
  setConfidence(tensionSurface, confidence.layer(drawn, c.workChart.land));
  probe.addSurface(std::move(tensionSurface));
  Surface naiveSurface = tinToProbeSurface("naive/base", c.naiveMesh->tin, q, "#94a3b8");
  setConfidence(naiveSurface, confidence.layer(c.naiveMesh->tin, c.workChart.land));
  probe.addSurface(std::move(naiveSurface));
}

void emitSegmentsLayer(SceneProbe &probe, const std::vector<Segment> &segs, const Quantizer &q, const Attr &a, double z)
{
  if (segs.empty())
    return;
  std::vector<Vec3> pts;
  pts.reserve(segs.size() * 2);
  for (const Segment &s : segs)
  {
    pts.push_back(Vec3{q.toWorldX(s.a.x), q.toWorldY(s.a.y), z});
    pts.push_back(Vec3{q.toWorldX(s.b.x), q.toWorldY(s.b.y), z});
  }
  probe.addSegments(pts, a);
}

void emitContourLayers(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> cPts;
  std::vector<Vec3> rPts;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
    {
      std::vector<Vec3> &dst = s.restored ? rPts : cPts;
      dst.push_back(Vec3{q.toWorldX(s.a.x), q.toWorldY(s.a.y), c.level});
      dst.push_back(Vec3{q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level});
    }
  const DepareRestoration restoration = restoreDepareIsobaths(chart);
  for (const Contour &c : restoration.contours)
    for (const Segment &s : c.segments)
    {
      rPts.push_back(Vec3{q.toWorldX(s.a.x), q.toWorldY(s.a.y), c.level});
      rPts.push_back(Vec3{q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level});
    }
  if (!cPts.empty())
    probe.addSegments(cPts, Attr{"map/contours", "#94a3b8", 1.0, {}});
  if (!rPts.empty())
    probe.addSegments(rPts, Attr{"map/contours-restored", "#22d3ee", 1.0, {}});
}

void emitChartBaseLayers(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  emitContourLayers(probe, chart, q);

  std::vector<Vec3> wPts;
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 1; i < w.line.size(); ++i)
    {
      const double z = wallDryDepth(w);
      wPts.push_back(Vec3{q.toWorldX(w.line[i - 1].x), q.toWorldY(w.line[i - 1].y), z});
      wPts.push_back(Vec3{q.toWorldX(w.line[i].x), q.toWorldY(w.line[i].y), z});
    }
  }
  if (!wPts.empty())
    probe.addSegments(wPts, Attr{"map/walls", "#f59e0b", 2.0, {}});
}

void emitSoundingsLayer(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> sPts;
  sPts.reserve(chart.soundings.size());
  for (const Sounding &sd : chart.soundings)
    sPts.push_back(Vec3{q.toWorldX(sd.pos.x), q.toWorldY(sd.pos.y), sd.depth});
  if (!sPts.empty())
    probe.addPoints(sPts, Attr{"map/soundings", "#e2e8f0", 3.0, {}});
}

double maxOriginalDepthDiff(const CdtInput &baseIn, const TensionSurfaceResult &res)
{
  double worst = 0.0;
  const std::size_t origN = static_cast<std::size_t>(res.stats.originalNodes);
  for (std::size_t i = 0; i < origN && i < baseIn.depth.size() && i < res.input.depth.size(); ++i)
    worst = std::max(worst, std::abs(baseIn.depth[i] - res.input.depth[i]));
  return worst;
}

struct ResolvedSpec
{
  std::string chartPath;
  std::optional<std::array<double, 4>> crop;
  double holdout = 0.0;
  std::string presetId;
  std::string label;
};

ResolvedSpec resolveRequestSpec(const TensionRecomputeRequest &req)
{
  ResolvedSpec r{req.chartPath, req.crop, req.holdoutLevel, req.preset, req.chartPath};
  if (req.preset.empty())
    return r;
  const std::optional<RecomputePreset> p = findRecomputePreset(req.preset);
  if (!p)
    throw std::runtime_error("unknown recompute preset: " + req.preset);
  r.chartPath = p->chartPath;
  if (p->hasCrop && !r.crop)
    r.crop = p->crop;
  if (r.holdout <= 0.0)
    r.holdout = p->holdoutLevel;
  r.label = p->label;
  return r;
}

std::string makeCacheKey(const std::string &chartPath, const std::optional<std::array<double, 4>> &crop, double holdout,
                         const TensionSurfaceParams &params)
{
  std::ostringstream oss;
  oss << std::setprecision(17) << chartPath << "|";
  if (crop)
    oss << (*crop)[0] << "," << (*crop)[1] << "," << (*crop)[2] << "," << (*crop)[3];
  oss << "|" << holdout << "|mesh=" << tensionMeshKey(params);
  return oss.str();
}

void populateHoldoutLayerAndMetrics(SceneProbe &probe, const TensionRecomputeSession::CachedScene &c,
                                    const TinField &surface, const ConfidenceField &confidence,
                                    TensionRecomputeMetrics &metrics)
{
  const Quantizer &q = c.naiveMesh->quant;
  const std::vector<bool> land = isobathFaceMask(surface, c.workChart);
  const TinField tensTin = drawTin(surface, {.undrawn = &land}).tin;
  std::vector<IsoLevel> synthIso{contourLevel(tensTin, c.holdoutLevel, isobathFaceMask(tensTin, c.workChart))};
  confidence.attach(synthIso, tensTin);
  const std::vector<Segment> synthSegs = isoToSegments(synthIso.front());
  emitSegmentsLayer(probe, c.truthSegments, q, Attr{"truth/holdout", "#00ff88", 0.0, {}}, c.holdoutLevel);
  emitSegmentsLayer(probe, c.naiveIsoSegments, q, Attr{"naive/isobath", "#ff6b6b", 0.0, {}}, c.holdoutLevel);
  addIsobaths(probe, synthIso, q, "synthetic/live");

  const BracketDeviation recon = directionalBracketedDeviation(
      {&synthSegs, &c.truthSegments, &c.shallowSegments, &c.deepSegments, &q, 10.0, c.reachM});
  const BracketDeviation ref = directionalBracketedDeviation(
      {&c.truthSegments, &synthSegs, &c.shallowSegments, &c.deepSegments, &q, 10.0, c.reachM});
  const StripDevStats &rStats = recon.bracketed.n > 0 ? recon.bracketed : recon.unbounded;
  const StripDevStats &fStats = ref.bracketed.n > 0 ? ref.bracketed : ref.unbounded;
  metrics.reconMeanM = rStats.mean;
  metrics.refMeanM = fStats.mean;
  metrics.p95M = rStats.p95;
}

// The isobaths of the product (`leadline densify`) with its default parameters, by the same function.
void emitProductIsobaths(SceneProbe &probe, const TensionSurfaceResult &surface, const SparseChart &chart,
                         const ConfidenceField &confidence, const Quantizer &q)
{
  SurfaceBuild product;
  product.tin = surface.tin;
  product.input = surface.input;
  product.originalNodeCount = surface.stats.originalNodes;
  product.bedNode = surface.bedNode;
  sliceBuiltSurface(product, chart, SurfaceParams{});
  confidence.attach(product.isobaths, product.tin);
  addIsobaths(probe, product.isobaths, q, "synthetic/live");
}

void classifyAndMesh(const TensionSurfaceParams &params, TensionRecomputeSession::CachedScene &entry)
{
  const TinField &base = entry.naiveMesh->tin;
  entry.forms = classifyChart(base, entry.workChart);
  entry.odtCache = prepareTensionMesh(base, cdtInputFromChart(entry.workChart), entry.workChart, entry.forms, params);
}

TensionRecomputeSession::CachedScene buildCachedScene(const ResolvedSpec &spec, const TensionSurfaceParams &params)
{
  SparseChart full = readChart(spec.chartPath);
  if (spec.crop)
    full = cropChart(full, (*spec.crop)[0], (*spec.crop)[1], (*spec.crop)[2], (*spec.crop)[3]);
  TensionRecomputeSession::CachedScene entry;
  entry.label = spec.label;
  entry.holdoutLevel = spec.holdout;
  if (spec.holdout > 0.0)
  {
    const HoldoutChart held = holdOutLevel(full, spec.holdout);
    entry.workChart = held.chart;
    entry.truthSegments = held.referenceSegments;
    entry.hasHoldout = !entry.truthSegments.empty();
  }
  else
  {
    entry.workChart = std::move(full);
  }
  entry.workChart = withRestoredIsobaths(entry.workChart);
  entry.naiveMesh.emplace(buildMeshFromChart(entry.workChart));
  entry.landMask = isobathFaceMask(entry.naiveMesh->tin, entry.workChart);
  if (entry.hasHoldout)
  {
    entry.naiveIsoSegments = isoToSegments(contourLevel(entry.naiveMesh->tin, spec.holdout, entry.landMask));
    pickBracketSegments(entry.workChart, spec.holdout, entry.shallowSegments, entry.deepSegments);
  }
  classifyAndMesh(params, entry);
  return entry;
}

} // namespace

const std::vector<RecomputePreset> &recomputePresets()
{
  static const std::vector<RecomputePreset> kPresets = {
      {"gr3cfqqk_rc22",
       "GR3CFQQK bay (H=50m)",
       "data/enc/crossband/GR3CFQQK.chart",
       true,
       {30810.0, 3652.0, 35810.0, 8652.0},
       50.0},
      {"gr4app12_rc22",
       "GR4APP12 shoal/shelf (H=50m)",
       "data/enc/crossband/GR4APP12.chart",
       true,
       {30923.0, 40398.0, 35923.0, 45398.0},
       50.0},
      {"us5ny1cm", "US5NY1CM harbour", "tests/fixtures/real/enc_us5ny1cm_sub.chart", false, {0.0, 0.0, 0.0, 0.0}, 0.0},
  };
  return kPresets;
}

std::optional<RecomputePreset> findRecomputePreset(const std::string &id)
{
  for (const RecomputePreset &p : recomputePresets())
  {
    if (p.id == id)
      return p;
  }
  return std::nullopt;
}

SparseChart cropChart(const SparseChart &chart, double x0, double y0, double x1, double y1)
{
  SparseChart dst;
  dst.scaleX = chart.scaleX;
  dst.scaleY = chart.scaleY;
  dst.originX = chart.originX;
  dst.originY = chart.originY;
  const Quantizer q = quantizerFromChart(chart);
  const std::array<double, 4> box{std::min(x0, x1), std::min(y0, y1), std::max(x0, x1), std::max(y0, y1)};
  const GridBox gridBox = makeGridBox(q, box);
  cropContours(chart, gridBox, dst);
  for (const Sounding &sd : chart.soundings)
  {
    if (inGridBox(sd.pos, gridBox))
      dst.soundings.push_back(sd);
  }
  cropWalls(chart, gridBox, dst);
  cropPolygons(chart, gridBox, dst);
  return dst;
}

void TensionRecomputeSession::evictLru()
{
  while (cache_.size() > kMaxCachedScenes)
  {
    auto oldest = cache_.begin();
    for (auto it = cache_.begin(); it != cache_.end(); ++it)
    {
      if (it->second.lastUsed < oldest->second.lastUsed)
        oldest = it;
    }
    cache_.erase(oldest);
  }
}

const TensionRecomputeSession::CachedScene &TensionRecomputeSession::getOrPrepare(const TensionRecomputeRequest &req,
                                                                                  std::string &presetIdOut)
{
  const ResolvedSpec spec = resolveRequestSpec(req);
  presetIdOut = spec.presetId;
  const std::string key = makeCacheKey(spec.chartPath, spec.crop, spec.holdout, req.params);
  const auto it = cache_.find(key);
  if (it != cache_.end())
  {
    it->second.lastUsed = ++useCounter_;
    return it->second.scene;
  }
  CacheEntry entry{buildCachedScene(spec, req.params), ++useCounter_};
  const auto inserted = cache_.emplace(key, std::move(entry));
  evictLru();
  return inserted.first->second.scene;
}

OutputProvenance recomputeProvenance(const TensionSurfaceParams &tension)
{
  SurfaceParams surfaceParams;
  surfaceParams.tension = tension;
  return params::makeOutputProvenance(surface::SurfaceMethod::Tension, surfaceParams);
}

RecomputeOutput TensionRecomputeSession::recompute(const TensionRecomputeRequest &req)
{
  const auto t0 = std::chrono::steady_clock::now();
  std::string presetId;
  const CachedScene &c = getOrPrepare(req, presetId);
  const TensionSurfaceResult res = solveTensionSurface(c.odtCache, c.naiveMesh->tin, c.workChart, c.forms, req.params);
  const Quantizer &q = c.naiveMesh->quant;

  RecomputeOutput out;
  out.presetId = presetId;
  out.label = c.label;
  out.maxOriginalDiffM = maxOriginalDepthDiff(c.odtCache.input, res);
  out.metrics = {res.stats.usedDepthPower, 0.0,         0.0, 0.0, 0.0, res.stats.originalNodes, res.stats.freeNodes,
                 c.holdoutLevel,           c.hasHoldout};

  out.provenance = recomputeProvenance(req.params);

  SceneProbe probe;
  const auto st = probe.stage("tension");
  const ConfidenceField confidence(c.workChart);
  emitProductSurfaces(probe, c, res, confidence);
  emitChartBaseLayers(probe, c.workChart, q);
  emitSoundingsLayer(probe, c.workChart, q);
  if (c.hasHoldout)
    populateHoldoutLayerAndMetrics(probe, c, res.tin, confidence, out.metrics);
  else
    emitProductIsobaths(probe, res, c.workChart, confidence, q);
  out.scene = probe.scene();
  out.metrics.wallMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  return out;
}

void writeRecomputeJson(const RecomputeOutput &out, std::ostream &os)
{
  const auto &m = out.metrics;
  os << std::setprecision(12) << "{\"preset\":\"" << out.presetId << "\",\"label\":\"" << out.label << "\","
     << "\"maxOriginalDiffM\":" << out.maxOriginalDiffM << ",\"metrics\":{\"usedDepthPower\":" << m.usedDepthPower
     << ",\"recon_mean_m\":" << m.reconMeanM << ",\"ref_mean_m\":" << m.refMeanM << ",\"p95_m\":" << m.p95M
     << ",\"wall_ms\":" << m.wallMs << ",\"originalNodes\":" << m.originalNodes << ",\"freeNodes\":" << m.freeNodes
     << ",\"holdoutLevel\":" << m.holdoutLevel << ",\"hasHoldout\":" << (m.hasHoldout ? "true" : "false")
     << "},\"provenance\":{\"method\":\"" << out.provenance.method << "\",\"params_hash\":\""
     << out.provenance.paramsHash << "\",\"git_describe\":\"" << out.provenance.gitDescribe << "\"},\"scene\":";
  writeProbeJson(out.scene, os, &out.provenance);
  os << "}";
}

} // namespace leadline
