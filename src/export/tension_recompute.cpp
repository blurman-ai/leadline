#include "export/tension_recompute.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <ostream>
#include <sstream>
#include <stdexcept>

#include "contour_tin.h"
#include "densify.h"
#include "export/probe_json.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "validate/strip_bench.h"

namespace leadline
{
namespace
{

bool inWorldBox(const Point &p, const Quantizer &q, const std::array<double, 4> &box)
{
  const double wx = q.toWorldX(p.x);
  const double wy = q.toWorldY(p.y);
  return wx >= box[0] && wx <= box[2] && wy >= box[1] && wy <= box[3];
}

bool segHitsBox(const Segment &s, const Quantizer &q, const std::array<double, 4> &box)
{
  return inWorldBox(s.a, q, box) || inWorldBox(s.b, q, box);
}

void cropContours(const SparseChart &src, const Quantizer &q, const std::array<double, 4> &box, SparseChart &dst)
{
  for (const Contour &c : src.contours)
  {
    Contour kept;
    kept.level = c.level;
    for (const Segment &s : c.segments)
    {
      if (segHitsBox(s, q, box))
        kept.segments.push_back(s);
    }
    if (!kept.segments.empty())
      dst.contours.push_back(std::move(kept));
  }
}

void cropWalls(const SparseChart &src, const Quantizer &q, const std::array<double, 4> &box, SparseChart &dst)
{
  for (const Wall &w : src.walls)
  {
    Wall cur;
    for (const Point &pt : w.line)
    {
      if (inWorldBox(pt, q, box))
      {
        cur.line.push_back(pt);
      }
      else if (cur.line.size() >= 2)
      {
        dst.walls.push_back(std::move(cur));
        cur = Wall{};
      }
      else
      {
        cur.line.clear();
      }
    }
    if (cur.line.size() >= 2)
      dst.walls.push_back(std::move(cur));
  }
}

void cropPolygons(const SparseChart &src, const Quantizer &q, const std::array<double, 4> &box, SparseChart &dst)
{
  for (const DeparePolygon &dp : src.depare)
  {
    const bool any =
        std::any_of(dp.boundary.begin(), dp.boundary.end(), [&](const Segment &s) { return segHitsBox(s, q, box); });
    if (any)
      dst.depare.push_back(dp);
  }
  for (const LandArea &la : src.land)
  {
    const bool any =
        std::any_of(la.boundary.begin(), la.boundary.end(), [&](const Segment &s) { return segHitsBox(s, q, box); });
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

void emitIsoLevelsLayer(SceneProbe &probe, const std::string &name, const std::vector<IsoLevel> &isos,
                        const Quantizer &q, const std::string &color)
{
  std::vector<Vec3> pts;
  for (const IsoLevel &lv : isos)
  {
    for (const IsoSeg &s : lv.segs)
    {
      pts.push_back(Vec3{q.toWorldX(s.ax), q.toWorldY(s.ay), lv.level});
      pts.push_back(Vec3{q.toWorldX(s.bx), q.toWorldY(s.by), lv.level});
    }
  }
  if (!pts.empty())
    probe.addSegments(pts, Attr{name, color, 0.0, {}});
}

void emitChartBaseLayers(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> cPts;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      cPts.push_back(Vec3{q.toWorldX(s.a.x), q.toWorldY(s.a.y), c.level});
      cPts.push_back(Vec3{q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level});
    }
  }
  if (!cPts.empty())
    probe.addSegments(cPts, Attr{"map/contours", "#94a3b8", 1.0, {}});

  std::vector<Vec3> wPts;
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 1; i < w.line.size(); ++i)
    {
      wPts.push_back(Vec3{q.toWorldX(w.line[i - 1].x), q.toWorldY(w.line[i - 1].y), 0.0});
      wPts.push_back(Vec3{q.toWorldX(w.line[i].x), q.toWorldY(w.line[i].y), 0.0});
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

std::string makeCacheKey(const std::string &chartPath, const std::optional<std::array<double, 4>> &crop, double holdout)
{
  std::ostringstream oss;
  oss << chartPath << "|";
  if (crop)
    oss << (*crop)[0] << "," << (*crop)[1] << "," << (*crop)[2] << "," << (*crop)[3];
  oss << "|" << holdout;
  return oss.str();
}

void populateHoldoutLayerAndMetrics(SceneProbe &probe, const TensionRecomputeSession::CachedScene &c,
                                    const TinField &tensTin, const std::vector<bool> &tensMask,
                                    TensionRecomputeMetrics &metrics)
{
  const Quantizer &q = c.naiveMesh->quant;
  const IsoLevel synthIso = contourLevel(tensTin, c.holdoutLevel, tensMask);
  const std::vector<Segment> synthSegs = isoToSegments(synthIso);
  emitSegmentsLayer(probe, c.truthSegments, q, Attr{"truth/holdout", "#00ff88", 0.0, {}}, c.holdoutLevel);
  emitSegmentsLayer(probe, c.naiveIsoSegments, q, Attr{"naive/isobath", "#ff6b6b", 0.0, {}}, c.holdoutLevel);
  emitIsoLevelsLayer(probe, "synthetic/live", {synthIso}, q, "#38bdf8");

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

DensifyParams recomputeDensifyParams()
{
  DensifyParams dp;
  dp.interval = 2.0;
  return dp;
}

void emitAdaptiveSynthetic(SceneProbe &probe, const TinField &tin, const SparseChart &chart,
                           const std::vector<bool> &mask, const Quantizer &q)
{
  const DensifyParams dp = recomputeDensifyParams();
  const std::vector<double> levels = densifiedLevels(chart, dp);
  emitIsoLevelsLayer(probe, "synthetic/live", densifyAdaptive(tin, chart.scaleX, dp, levels, mask), q, "#38bdf8");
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
  entry.naiveMesh.emplace(buildMeshFromChart(entry.workChart));
  entry.landMask = landFaceMask(entry.naiveMesh->tin, entry.workChart);
  if (entry.hasHoldout)
  {
    entry.naiveIsoSegments = isoToSegments(contourLevel(entry.naiveMesh->tin, spec.holdout, entry.landMask));
    pickBracketSegments(entry.workChart, spec.holdout, entry.shallowSegments, entry.deepSegments);
  }
  entry.odtCache =
      prepareTensionMesh(entry.naiveMesh->tin, cdtInputFromChart(entry.workChart), entry.workChart, params);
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
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const std::array<double, 4> box{std::min(x0, x1), std::min(y0, y1), std::max(x0, x1), std::max(y0, y1)};
  cropContours(chart, q, box, dst);
  for (const Sounding &sd : chart.soundings)
  {
    if (inWorldBox(sd.pos, q, box))
      dst.soundings.push_back(sd);
  }
  cropWalls(chart, q, box, dst);
  cropPolygons(chart, q, box, dst);
  return dst;
}

const TensionRecomputeSession::CachedScene &TensionRecomputeSession::getOrPrepare(const TensionRecomputeRequest &req,
                                                                                  std::string &presetIdOut)
{
  const ResolvedSpec spec = resolveRequestSpec(req);
  presetIdOut = spec.presetId;
  const std::string key = makeCacheKey(spec.chartPath, spec.crop, spec.holdout);
  const auto it = cache_.find(key);
  if (it != cache_.end())
    return it->second;
  return cache_.emplace(key, buildCachedScene(spec, req.params)).first->second;
}

OutputProvenance recomputeProvenance(const TensionSurfaceParams &tension)
{
  SurfaceParams surfaceParams;
  surfaceParams.tension = tension;
  surfaceParams.densify = recomputeDensifyParams();
  return params::makeOutputProvenance(surface::SurfaceMethod::Tension, surfaceParams);
}

RecomputeOutput TensionRecomputeSession::recompute(const TensionRecomputeRequest &req)
{
  const auto t0 = std::chrono::steady_clock::now();
  std::string presetId;
  const CachedScene &c = getOrPrepare(req, presetId);
  const TensionSurfaceResult res = solveTensionSurface(c.odtCache, c.naiveMesh->tin, c.workChart, req.params);
  const std::vector<bool> tensMask = landFaceMask(res.tin, c.workChart);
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
  probe.addSurface(tinToProbeSurface("tension/live", res.tin, q, ""));
  probe.addSurface(tinToProbeSurface("naive/base", c.naiveMesh->tin, q, "#94a3b8"));
  emitChartBaseLayers(probe, c.workChart, q);
  emitSoundingsLayer(probe, c.workChart, q);
  if (c.hasHoldout)
    populateHoldoutLayerAndMetrics(probe, c, res.tin, tensMask, out.metrics);
  else
    emitAdaptiveSynthetic(probe, res.tin, c.workChart, tensMask, q);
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
