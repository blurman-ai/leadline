#include "service/service_worker.h"

#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "depare_contour.h"
#include "export/confidence_attributes.h"
#include "export/probe_json.h"
#include "export/quay_skin.h"
#include "export/tension_recompute.h"
#include "geomorph/confidence.h"
#include "interpolate/curved_tin.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "tin_build.h"

namespace leadline::service
{
namespace
{

using params::JsonKind;
using params::JsonValue;

std::string jsonEscape(const std::string &s)
{
  std::string out;
  out.reserve(s.size() + 8);
  for (const char c : s)
  {
    if (c == '"' || c == '\\')
      out.push_back('\\');
    if (c == '\n')
      out += "\\n";
    else if (c == '\r')
      out += "\\r";
    else if (c == '\t')
      out += "\\t";
    else if (c >= 0x20)
      out.push_back(c);
  }
  return out;
}

std::string jsonString(const std::string &s) { return "\"" + jsonEscape(s) + "\""; }

const JsonValue *member(const JsonValue &object, const std::string &key)
{
  if (object.kind != JsonKind::Object)
    return nullptr;
  const auto it = object.object.find(key);
  return it == object.object.end() ? nullptr : &it->second;
}

std::string stringMember(const JsonValue &object, const std::string &key, const std::string &fallback = "")
{
  const JsonValue *v = member(object, key);
  if (v == nullptr)
    return fallback;
  if (v->kind != JsonKind::String)
    throw std::invalid_argument(key + " must be a string");
  return v->string;
}

std::array<double, 4> parseCropArray(const JsonValue &value)
{
  if (value.kind != JsonKind::Array || value.array.size() != 4)
    throw std::invalid_argument("crop must be [x0,y0,x1,y1]");
  std::array<double, 4> crop{};
  for (std::size_t i = 0; i < 4; ++i)
  {
    if (value.array[i].kind != JsonKind::Number)
      throw std::invalid_argument("crop entries must be numbers");
    crop[i] = value.array[i].number;
  }
  return crop;
}

std::optional<std::array<double, 4>> cropMember(const JsonValue &object)
{
  const JsonValue *v = member(object, "crop");
  if (v == nullptr || v->kind == JsonKind::Null)
    return std::nullopt;
  return parseCropArray(*v);
}

void applyOneParam(SurfaceParams &params, const std::string &key, const JsonValue &value)
{
  static constexpr params::ParamGroup kGroups[] = {params::ParamGroup::Densify, params::ParamGroup::Scheduler,
                                                   params::ParamGroup::Tension};
  for (const params::ParamGroup group : kGroups)
  {
    if (params::findParam(group, key) == nullptr)
      continue;
    JsonValue one;
    one.kind = JsonKind::Object;
    one.object.emplace(key, value);
    params::applyParamsJson(params, group, one);
    return;
  }
  throw std::invalid_argument("unknown generation parameter: " + key);
}

void applyParamsObject(SurfaceParams &params, const JsonValue &object)
{
  if (object.kind != JsonKind::Object)
    throw std::invalid_argument("params must be a JSON object");
  for (const auto &entry : object.object)
  {
    if (entry.first == "densify")
      params::applyParamsJson(params, params::ParamGroup::Densify, entry.second);
    else if (entry.first == "scheduler")
      params::applyParamsJson(params, params::ParamGroup::Scheduler, entry.second);
    else if (entry.first == "tension")
      params::applyParamsJson(params, params::ParamGroup::Tension, entry.second);
    else
      applyOneParam(params, entry.first, entry.second);
  }
}

void applyRequestParams(SurfaceParams &params, const JsonValue &request)
{
  if (const JsonValue *v = member(request, "params"))
    applyParamsObject(params, *v);
}

bool applyRecomputeKey(TensionRecomputeRequest &req, const std::string &key, const JsonValue &value)
{
  if (key == "preset")
  {
    if (value.kind != JsonKind::String)
      throw std::invalid_argument("preset must be a string");
    req.preset = value.string;
    return true;
  }
  if (key == "chart")
  {
    if (value.kind != JsonKind::String)
      throw std::invalid_argument("chart must be a string");
    req.chartPath = value.string;
    return true;
  }
  if (key == "holdout")
  {
    if (value.kind != JsonKind::Number)
      throw std::invalid_argument("holdout must be a number");
    req.holdoutLevel = value.number;
    return true;
  }
  if (key == "crop")
  {
    req.crop = parseCropArray(value);
    return true;
  }
  return false;
}

void mergeRecomputeParams(JsonValue &tension, const JsonValue &params)
{
  if (params.kind != JsonKind::Object)
    throw std::invalid_argument("params must be a JSON object");
  for (const auto &param : params.object)
  {
    if (param.first != "tension")
    {
      tension.object[param.first] = param.second;
      continue;
    }
    if (param.second.kind != JsonKind::Object)
      throw std::invalid_argument("params.tension must be a JSON object");
    for (const auto &nested : param.second.object)
      tension.object[nested.first] = nested.second;
  }
}

TensionRecomputeRequest parseRecomputeRequest(const JsonValue &root)
{
  if (root.kind != JsonKind::Object)
    throw std::invalid_argument("recompute request must be a JSON object");
  TensionRecomputeRequest req;
  JsonValue tension;
  tension.kind = JsonKind::Object;
  for (const auto &entry : root.object)
  {
    if (entry.first == "protocol" || entry.first == "id" || entry.first == "op")
      continue;
    if (applyRecomputeKey(req, entry.first, entry.second))
      continue;
    if (entry.first == "params")
      mergeRecomputeParams(tension, entry.second);
    else if (params::findParam(params::ParamGroup::Tension, entry.first) != nullptr)
      tension.object[entry.first] = entry.second;
    else
      throw std::invalid_argument("unknown recompute parameter: " + entry.first);
  }
  SurfaceParams surface;
  params::applyParamsJson(surface, params::ParamGroup::Tension, tension);
  req.params = surface.tension;
  return req;
}

ServiceWorker::PreparedKey parsePreparedKey(const JsonValue &request)
{
  ServiceWorker::PreparedKey key;
  key.chartPath = stringMember(request, "chart");
  if (key.chartPath.empty())
    throw std::invalid_argument("prepare requires chart");
  key.crop = cropMember(request);
  key.method = stringMember(request, "method", surfaceMethodInfo(surface::kDefaultSurfaceMethod).name);
  if (findSurfaceMethod(key.method) == nullptr)
    throw std::invalid_argument("unknown surface method: " + key.method);
  applyRequestParams(key.params, request);
  return key;
}

std::string preparedCacheKey(const ServiceWorker::PreparedKey &key)
{
  std::ostringstream out;
  out << std::setprecision(17) << key.chartPath << '|';
  if (key.crop)
    out << (*key.crop)[0] << ',' << (*key.crop)[1] << ',' << (*key.crop)[2] << ',' << (*key.crop)[3];
  out << '|' << key.method;
  if (key.method == "tension")
    out << '|' << tensionMeshKey(key.params.tension);
  return out.str();
}

TinField buildBaseTin(const CdtInput &input)
{
  ConstrainedTriangulation ct = delaunayConstrained(input.nodes, input.constraints);
  return buildTinField(std::move(ct), input.depth);
}

ServiceWorker::PreparedChart buildPrepared(const ServiceWorker::PreparedKey &key)
{
  ServiceWorker::PreparedChart out;
  out.chart = readChart(key.chartPath);
  if (key.crop)
    out.chart = cropChart(out.chart, (*key.crop)[0], (*key.crop)[1], (*key.crop)[2], (*key.crop)[3]);
  out.chart = withRestoredIsobaths(out.chart);
  out.method = findSurfaceMethod(key.method)->method;
  out.params = key.params;
  out.input = cdtInputFromChart(out.chart);
  out.baseTin = buildBaseTin(out.input);
  if (out.method == surface::SurfaceMethod::Tension)
  {
    out.forms = classifyChart(out.baseTin, out.chart);
    out.tensionCache = prepareTensionMesh(out.baseTin, out.input, out.chart, out.forms, key.params.tension);
  }
  return out;
}

void appendVec3(std::vector<Vec3> &pts, const Quantizer &q, const Point &a, const Point &b, double z)
{
  pts.push_back(Vec3{q.toWorldX(a.x), q.toWorldY(a.y), z});
  pts.push_back(Vec3{q.toWorldX(b.x), q.toWorldY(b.y), z});
}

void addContourSet(std::vector<Vec3> &pts, const std::vector<Contour> &contours, const Quantizer &q, bool restored)
{
  for (const Contour &c : contours)
    for (const Segment &s : c.segments)
      if (s.restored == restored)
        appendVec3(pts, q, s.a, s.b, c.level);
}

void addChartContours(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> pts;
  addContourSet(pts, chart.contours, q, false);
  if (!pts.empty())
    probe.addSegments(pts, Attr{"map/contours", "#94a3b8", 1.0, {}});
  pts.clear();
  addContourSet(pts, chart.contours, q, true);
  const DepareRestoration restoration = restoreDepareIsobaths(chart);
  addContourSet(pts, restoration.contours, q, true);
  if (!pts.empty())
    probe.addSegments(pts, Attr{"map/contours-restored", "#22d3ee", 1.0, {}});
}

void addChartBreaks(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> walls;
  for (const Wall &w : chart.walls)
    for (std::size_t i = 1; i < w.line.size(); ++i)
      appendVec3(walls, q, w.line[i - 1], w.line[i], wallDryDepth(w));
  if (!walls.empty())
    probe.addSegments(walls, Attr{"map/walls", "#f59e0b", 2.0, {}});
  std::vector<Vec3> land;
  for (const LandArea &area : chart.land)
    for (const Segment &s : area.boundary)
      appendVec3(land, q, s.a, s.b, 0.0);
  if (!land.empty())
    probe.addSegments(land, Attr{"map/land", "#a16207", 1.5, {}});
}

void addSoundings(SceneProbe &probe, const SparseChart &chart, const Quantizer &q)
{
  std::vector<Vec3> pts;
  pts.reserve(chart.soundings.size());
  for (const Sounding &s : chart.soundings)
    pts.push_back(Vec3{q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), s.depth});
  if (!pts.empty())
    probe.addPoints(pts, Attr{"map/soundings", "#e2e8f0", 3.0, {}});
}

Surface meshSurface(const std::string &name, const TinField &tin, const Quantizer &q)
{
  Surface out;
  out.name = name;
  out.verts.reserve(tin.ct.mesh.vertices.size());
  for (const Point &p : tin.ct.mesh.vertices)
    out.verts.push_back(Vec2{q.toWorldX(p.x), q.toWorldY(p.y)});
  out.tris.reserve(tin.ct.mesh.triangles.size());
  for (const Triangle &t : tin.ct.mesh.triangles)
    out.tris.push_back({t.a, t.b, t.c});
  out.z = tin.depth;
  return out;
}

void addUnknownQuaySides(SceneProbe &probe, const TinField &tin, const Quantizer &q)
{
  std::vector<Vec3> segments;
  for (const QuayPanel &side : tin.quayPanels)
    if (unknownQuaySide(tin, side))
      appendVec3(segments, q, tin.ct.mesh.vertices[side.a], tin.ct.mesh.vertices[side.b], side.topDepth);
  if (!segments.empty())
    probe.addSegments(segments, Attr{"map/quay depth unavailable", "#a55cd7", 2.0, {}});
}

std::string sceneJson(const ServiceWorker::SolveRecord &record)
{
  const SparseChart &chart = record.chart;
  const Quantizer q = quantizerFromChart(chart);
  SceneProbe probe;
  {
    const auto st = probe.stage("chart");
    addChartContours(probe, chart, q);
    addChartBreaks(probe, chart, q);
    addSoundings(probe, chart, q);
  }
  {
    const auto st = probe.stage("surface");
    TinField drawn = drawTin(record.surface.tin, {.undrawn = &record.surface.landMask}).tin;
    addQuaySkin(drawn);
    Surface surface = meshSurface("surface/" + record.provenance.method, drawn, q);
    const ConfidenceField confidence(chart);
    setConfidence(surface, confidence.layer(drawn, chart.land));
    probe.addSurface(std::move(surface));
    addUnknownQuaySides(probe, record.surface.tin, q);
  }
  {
    const auto st = probe.stage("isobaths");
    addIsobaths(probe, record.surface.isobaths, q, "synthetic/isobaths");
  }
  std::ostringstream out;
  out << std::setprecision(12);
  writeProbeJson(probe.scene(), out, &record.provenance);
  return out.str();
}

std::string metricsJson(const ServiceWorker::SolveRecord &record)
{
  std::size_t segments = 0;
  for (const IsoLevel &level : record.surface.isobaths)
    segments += level.segs.size();
  const std::size_t totalNodes = record.surface.tin.ct.mesh.vertices.size();
  const std::size_t originalNodes = static_cast<std::size_t>(std::max(0, record.surface.originalNodeCount));
  std::ostringstream out;
  out << "{\"method\":" << jsonString(record.provenance.method) << ",\"originalNodes\":" << originalNodes
      << ",\"totalNodes\":" << totalNodes << ",\"insertedNodes\":" << (totalNodes - originalNodes)
      << ",\"levels\":" << record.surface.isobaths.size() << ",\"segments\":" << segments
      << ",\"params_hash\":" << jsonString(record.provenance.paramsHash)
      << ",\"git_describe\":" << jsonString(record.provenance.gitDescribe) << '}';
  return out.str();
}

std::string errorResponse(const std::string &id, const std::string &message)
{
  return "{\"protocol\":1,\"id\":" + jsonString(id) +
         ",\"ok\":false,\"error\":{\"code\":\"bad_request\",\"message\":" + jsonString(message) + "}}";
}

std::string okPrefix(const std::string &id) { return "{\"protocol\":1,\"id\":" + jsonString(id) + ",\"ok\":true"; }

const ServiceWorker::PreparedChart *findPrepared(const std::map<std::string, ServiceWorker::PreparedChart> &prepared,
                                                 const std::map<std::string, std::string> &ids,
                                                 const std::string &publicId, std::string *keyOut = nullptr)
{
  for (const auto &entry : ids)
  {
    if (entry.second != publicId)
      continue;
    const auto it = prepared.find(entry.first);
    if (it == prepared.end())
      return nullptr;
    if (keyOut != nullptr)
      *keyOut = entry.first;
    return &it->second;
  }
  return nullptr;
}

} // namespace

const ServiceWorker::PreparedChart &ServiceWorker::prepare(const PreparedKey &key, bool &cacheHit,
                                                           std::string &cacheKey)
{
  cacheKey = preparedCacheKey(key);
  const auto it = prepared_.find(cacheKey);
  if (it != prepared_.end())
  {
    it->second.lastUsed = ++useCounter_;
    it->second.params = key.params; // same mesh, but the other parameters are those of this request
    cacheHit = true;
    return it->second;
  }
  PreparedChart built = buildPrepared(key);
  built.lastUsed = ++useCounter_;
  const auto inserted = prepared_.emplace(cacheKey, std::move(built));
  preparedIds_.emplace(cacheKey, "p" + std::to_string(nextPrepared_++));
  evictPrepared();
  cacheHit = false;
  return inserted.first->second;
}

ServiceWorker::SolveRecord ServiceWorker::solve(const PreparedChart &prepared, surface::SurfaceMethod method,
                                                const SurfaceParams &params)
{
  SolveRecord out;
  out.chart = prepared.chart;
  out.provenance = params::makeOutputProvenance(method, params);
  // The cached mesh serves only parameters that leave the mesh as it is; for others the surface is built anew.
  if (prepared.tensionCache && tensionMeshKey(params.tension) == tensionMeshKey(prepared.params.tension))
  {
    TensionSurfaceResult tension =
        solveTensionSurface(*prepared.tensionCache, prepared.baseTin, prepared.chart, prepared.forms, params.tension);
    out.surface.originalNodeCount = tension.stats.originalNodes;
    out.surface.input = std::move(tension.input);
    out.surface.tin = std::move(tension.tin);
    out.surface.bedNode = std::move(tension.bedNode);
    sliceBuiltSurface(out.surface, prepared.chart, params);
    attachIsoConfidence(out.surface, prepared.chart);
  }
  else
  {
    out.surface = buildSurface(prepared.chart, method, params);
  }
  return out;
}

void ServiceWorker::evictPrepared()
{
  while (prepared_.size() > kMaxPrepared)
  {
    auto oldest = prepared_.begin();
    for (auto it = prepared_.begin(); it != prepared_.end(); ++it)
      if (it->second.lastUsed < oldest->second.lastUsed)
        oldest = it;
    preparedIds_.erase(oldest->first);
    prepared_.erase(oldest);
  }
}

void ServiceWorker::evictSolves()
{
  for (;;)
  {
    auto oldest = solves_.end();
    for (auto it = solves_.begin(); it != solves_.end(); ++it)
    {
      if (it->second.pinned)
        continue;
      if (oldest == solves_.end() || it->second.lastUsed < oldest->second.lastUsed)
        oldest = it;
    }
    if (solves_.size() <= kMaxSolves || oldest == solves_.end())
      return;
    solves_.erase(oldest);
  }
}

std::string ServiceWorker::handlePrepare(const std::string &id, const JsonValue &root)
{
  const PreparedKey key = parsePreparedKey(root);
  bool cacheHit = false;
  std::string cacheKey;
  const PreparedChart &prepared = prepare(key, cacheHit, cacheKey);
  const std::string publicId = preparedIds_.at(cacheKey);
  return okPrefix(id) + ",\"session\":" + jsonString(publicId) + ",\"cached\":" + (cacheHit ? "true" : "false") +
         ",\"chartNodes\":" + std::to_string(prepared.input.nodes.size()) + "}";
}

std::string ServiceWorker::handleSolve(const std::string &id, const JsonValue &root)
{
  const std::string sessionId = stringMember(root, "session");
  const PreparedChart *prepared = findPrepared(prepared_, preparedIds_, sessionId);
  if (prepared == nullptr)
    throw std::invalid_argument("unknown prepare session: " + sessionId);
  SurfaceParams solveParams = prepared->params;
  applyRequestParams(solveParams, root);
  SolveRecord record = solve(*prepared, prepared->method, solveParams);
  record.pinned = true;
  record.lastUsed = ++useCounter_;
  const std::string solveId = "r" + std::to_string(nextSolve_++);
  const auto inserted = solves_.emplace(solveId, std::move(record));
  evictSolves();
  return okPrefix(id) + ",\"solve\":" + jsonString(solveId) + ",\"metrics\":" + metricsJson(inserted.first->second) +
         "}";
}

std::string ServiceWorker::handleExportOrMetrics(const std::string &id, const JsonValue &root, bool exportScene)
{
  const std::string solveId = stringMember(root, "solve");
  const auto it = solves_.find(solveId);
  if (it == solves_.end())
    throw std::invalid_argument("unknown solve id: " + solveId);
  it->second.lastUsed = ++useCounter_;
  if (!exportScene)
    return okPrefix(id) + ",\"solve\":" + jsonString(solveId) + ",\"metrics\":" + metricsJson(it->second) + "}";
  return okPrefix(id) + ",\"solve\":" + jsonString(solveId) + ",\"scene\":" + sceneJson(it->second) + "}";
}

std::string ServiceWorker::handleCancel(const std::string &id, const JsonValue &root)
{
  const std::string target = stringMember(root, "target");
  bool cancelled = solves_.erase(target) > 0;
  std::string preparedKey;
  if (!cancelled && findPrepared(prepared_, preparedIds_, target, &preparedKey) != nullptr)
  {
    prepared_.erase(preparedKey);
    preparedIds_.erase(preparedKey);
    cancelled = true;
  }
  return okPrefix(id) + ",\"target\":" + jsonString(target) + ",\"cancelled\":" + (cancelled ? "true" : "false") +
         ",\"note\":\"active synchronous solves are cancelled by the pool through process termination\"}";
}

std::string ServiceWorker::handleRecompute(const std::string &id, const JsonValue &root)
{
  const TensionRecomputeRequest request = parseRecomputeRequest(root);
  const RecomputeOutput output = recompute_.recompute(request);
  std::ostringstream body;
  writeRecomputeJson(output, body);
  return okPrefix(id) + ",\"recompute\":" + body.str() + "}";
}

std::string ServiceWorker::dispatchOp(const std::string &id, const JsonValue &root, const std::string &op)
{
  if (op == "prepare")
    return handlePrepare(id, root);
  if (op == "solve")
    return handleSolve(id, root);
  if (op == "export" || op == "metrics")
    return handleExportOrMetrics(id, root, op == "export");
  if (op == "cancel")
    return handleCancel(id, root);
  if (op == "recompute")
    return handleRecompute(id, root);
  throw std::invalid_argument("unknown worker op: " + op);
}

std::string ServiceWorker::handleLine(const std::string &line)
{
  std::string id;
  try
  {
    const JsonValue root = params::parseJson(line);
    if (root.kind != JsonKind::Object)
      throw std::invalid_argument("request must be a JSON object");
    id = stringMember(root, "id");
    const std::string op = stringMember(root, "op");
    const JsonValue *protocol = member(root, "protocol");
    if (id.empty() || op.empty())
      throw std::invalid_argument("request requires string id and op");
    if (protocol == nullptr || protocol->kind != JsonKind::Number || protocol->number != kWorkerProtocolVersion)
      throw std::invalid_argument("unsupported worker protocol version");
    return dispatchOp(id, root, op);
  }
  catch (const std::exception &e)
  {
    return errorResponse(id, e.what());
  }
}

int runServiceWorker(std::istream &in, std::ostream &out)
{
  ServiceWorker worker;
  std::string line;
  while (std::getline(in, line))
  {
    if (line.empty())
      continue;
    out << worker.handleLine(line) << '\n' << std::flush;
  }
  return 0;
}

} // namespace leadline::service
