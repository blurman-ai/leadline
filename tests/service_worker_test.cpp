#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "chart_writer.h"
#include "densify.h"
#include "export/tension_recompute.h"
#include "interpolate/curved_tin.h"
#include "params/param_schema.h"
#include "service/service_worker.h"
#include "test_harness.h"
#include "test_scratch.h"

using namespace leadline;
using leadline::service::ServiceWorker;

namespace
{

using params::JsonKind;
using params::JsonValue;

const JsonValue *member(const JsonValue &object, const std::string &key)
{
  if (object.kind != JsonKind::Object)
  {
    return nullptr;
  }
  const auto it = object.object.find(key);
  return it == object.object.end() ? nullptr : &it->second;
}

bool responseOk(const std::string &text)
{
  const JsonValue root = params::parseJson(text);
  const JsonValue *ok = member(root, "ok");
  return ok != nullptr && ok->kind == JsonKind::Bool && ok->boolean;
}

double numberField(const JsonValue &object, const std::string &key)
{
  const JsonValue *value = member(object, key);
  return value != nullptr && value->kind == JsonKind::Number ? value->number : -1.0;
}

double metricNumber(const std::string &text, const std::string &key)
{
  const JsonValue root = params::parseJson(text);
  const JsonValue *metrics = member(root, "metrics");
  return metrics == nullptr ? -1.0 : numberField(*metrics, key);
}

std::string metricString(const std::string &text, const std::string &key)
{
  const JsonValue root = params::parseJson(text);
  const JsonValue *metrics = member(root, "metrics");
  const JsonValue *value = metrics == nullptr ? nullptr : member(*metrics, key);
  return value != nullptr && value->kind == JsonKind::String ? value->string : "";
}

void expectBadRequest(const std::string &response, const std::string &message)
{
  CHECK(!responseOk(response));
  CHECK(response.find(message) != std::string::npos);
}

std::string writePointsChart()
{
  SparseChart chart;
  for (int y = 0; y < 5; ++y)
  {
    for (int x = 0; x < 5; ++x)
    {
      chart.soundings.push_back(Sounding{Point{x * 100, y * 100}, 10.0 + x + y});
    }
  }
  const std::string path = lltest::scratchPath("service_worker_points.chart");
  writeChart(chart, path);
  return path;
}

Contour rectangle(double level, int x0, int y0, int x1, int y1)
{
  return Contour{level,
                 {Segment{Point{x0, y0}, Point{x1, y0}}, Segment{Point{x1, y0}, Point{x1, y1}},
                  Segment{Point{x1, y1}, Point{x0, y1}}, Segment{Point{x0, y1}, Point{x0, y0}}}};
}

std::string writeContourChart()
{
  SparseChart chart;
  chart.contours = {rectangle(10.0, 0, 0, 1000, 1000), rectangle(20.0, 250, 250, 750, 750)};
  chart.soundings = {Sounding{Point{100, 100}, 9.0}, Sounding{Point{900, 100}, 11.0}, Sounding{Point{100, 900}, 11.0},
                     Sounding{Point{500, 500}, 21.0}};
  const std::string path = lltest::scratchPath("service_worker_contours.chart");
  writeChart(chart, path);
  return path;
}

// Two winding 2 m isobaths with soundings along the middle: the product lays a channel bed here. The 6 m isobath apart
// gives levels to draw in between.
std::string writeChannelChart()
{
  SparseChart chart;
  const auto middleAt = [](int x) { return static_cast<int>(std::lround(250.0 * std::sin(x / 500.0))); };
  for (const int side : {60, -60})
  {
    Contour wall{2.0, {}};
    for (int x = 0; x < 2000; x += 40)
      wall.segments.push_back({Point{x, middleAt(x) + side}, Point{x + 40, middleAt(x + 40) + side}});
    chart.contours.push_back(wall);
    for (int x = 200; x < 2000; x += 400)
      chart.soundings.push_back(Sounding{Point{x, middleAt(x) + side * 6}, 1.0});
  }
  for (int x = 200; x < 2000; x += 400)
    chart.soundings.push_back(Sounding{Point{x, middleAt(x)}, 8.0});
  chart.contours.push_back(Contour{6.0, {Segment{Point{0, 1000}, Point{2000, 1000}}}});
  const std::string path = lltest::scratchPath("service_worker_channel.chart");
  writeChart(chart, path);
  return path;
}

// A pocket inside one isobath with one sounding: the slope from the ring to the sounding is an assumption. The second
// ring stands apart; the levels between the two are drawn in the pocket.
std::string writePocketChart()
{
  SparseChart chart;
  chart.contours = {rectangle(10.0, 0, 0, 1000, 1000), rectangle(20.0, 2000, 0, 3000, 1000)};
  chart.soundings = {Sounding{Point{500, 500}, 15.0}};
  const std::string path = lltest::scratchPath("service_worker_pocket.chart");
  writeChart(chart, path);
  return path;
}

// Segments drawn in one layer of a scene: two points each.
double segmentsIn(const std::string &scene, const std::string &layer)
{
  const std::size_t from = scene.find("\"pts\":[[", scene.find('"' + layer + '"'));
  const std::size_t to = scene.find("]]", from);
  CHECK(to != std::string::npos);
  double points = 1.0;
  for (std::size_t i = scene.find("],[", from); i < to; i = scene.find("],[", i + 1))
    points += 1.0;
  return points / 2.0;
}

std::string prepareJson(const std::string &chartPath, const std::string &crop)
{
  return "{\"protocol\":1,\"id\":\"prep\",\"op\":\"prepare\",\"chart\":\"" + chartPath +
         "\",\"method\":\"naive\",\"crop\":" + crop + "}";
}

std::string prepareWithParamsJson(const std::string &chartPath)
{
  return "{\"protocol\":1,\"id\":\"prep\",\"op\":\"prepare\",\"chart\":\"" + chartPath +
         "\",\"method\":\"naive\",\"crop\":[0,0,100,100],\"params\":{\"densify\":{\"maxStride\":2},"
         "\"scheduler\":{\"budget\":17},\"tension\":{\"odtIters\":0},\"interval\":3.0}}";
}

std::string solveJson(const std::string &id, const std::string &params = "")
{
  return "{\"protocol\":1,\"id\":\"" + id + "\",\"op\":\"solve\",\"session\":\"p1\"" + params + "}";
}

std::string recomputeJson(const std::string &chartPath)
{
  return "{\"protocol\":1,\"id\":\"rec\",\"op\":\"recompute\",\"chart\":\"" + chartPath +
         "\",\"holdout\":18.0,\"crop\":[0,0,1000,1000],\"params\":{\"densityFactor\":0.2,"
         "\"maxFreeNodes\":20,\"tension\":{\"odtIters\":0,\"harmonicWarmIters\":0,\"pcgIters\":0}}}";
}

using WorldPoints = std::vector<std::array<double, 3>>;

// The ends of all isobath segments in metres, ordered by coordinates: the scene splits them into two layers (#257).
WorldPoints isobathPoints(const SurfaceBuild &surface, const SparseChart &chart)
{
  const Quantizer q = quantizerFromChart(chart);
  WorldPoints out;
  for (const IsoLevel &level : surface.isobaths)
  {
    for (const IsoSeg &s : level.segs)
    {
      out.push_back({gridToWorldX(q, s.ax), gridToWorldY(q, s.ay), level.level});
      out.push_back({gridToWorldX(q, s.bx), gridToWorldY(q, s.by), level.level});
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

WorldPoints drawnIsobaths(const JsonValue &scene)
{
  WorldPoints out;
  for (const JsonValue &layer : member(scene, "layers")->array)
  {
    if (member(layer, "name")->string.rfind("synthetic/", 0) != 0)
      continue;
    for (const JsonValue &prim : member(layer, "prims")->array)
      for (const JsonValue &p : member(prim, "pts")->array)
        out.push_back({p.array.at(0).number, p.array.at(1).number, p.array.at(2).number});
  }
  std::sort(out.begin(), out.end());
  return out;
}

double worstDifference(const WorldPoints &a, const WorldPoints &b)
{
  if (a.empty() || a.size() != b.size())
    return std::numeric_limits<double>::infinity();
  double worst = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
    for (std::size_t k = 0; k < 3; ++k)
      worst = std::max(worst, std::abs(a[i][k] - b[i][k]));
  return worst;
}

// Solves session p1 with `paramsJson` and compares with the default method of the library under `params`.
void checkSolveIsProduct(ServiceWorker &worker, const std::string &paramsJson, const std::string &path,
                         const SurfaceParams &params)
{
  const SparseChart chart = readChart(path);
  const SurfaceBuild product = buildSurface(chart, surface::kDefaultSurfaceMethod, params);
  const std::string solved = worker.handleLine(solveJson("solve", paramsJson));
  REQUIRE(responseOk(solved));
  CHECK(metricString(solved, "params_hash") ==
        params::makeOutputProvenance(surface::kDefaultSurfaceMethod, params).paramsHash);
  const JsonValue answer = params::parseJson(solved);
  const JsonValue exported = params::parseJson(worker.handleLine(
      R"({"protocol":1,"id":"export","op":"export","solve":")" + member(answer, "solve")->string + "\"}"));
  const JsonValue *scene = member(exported, "scene");
  REQUIRE(scene != nullptr);
  CHECK(worstDifference(drawnIsobaths(*scene), isobathPoints(product, chart)) < 1e-6);
  const JsonValue *z = member(member(*scene, "surfaces")->array.at(0), "z");
  // The triangles that show the curved surface, not the flat ones between its vertices.
  const std::vector<double> want = drawTin(product.tin, {.undrawn = &product.landMask}).tin.depth;
  CHECK(want.size() > product.tin.depth.size());
  REQUIRE(z != nullptr && z->array.size() == want.size());
  double worst = 0.0;
  for (std::size_t i = 0; i < want.size(); ++i)
    worst = std::max(worst, std::abs(z->array[i].number - want[i]));
  CHECK(worst < 1e-9);
}

} // namespace

// Malformed input and envelope errors are protocol responses, not crashes or partial output.
LL_TEST(service_worker_bad_envelope_is_json_error)
{
  ServiceWorker worker;
  expectBadRequest(worker.handleLine("not json"), "json parse error");
  expectBadRequest(worker.handleLine("[]"), "request must be a JSON object");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"x"})"), "request requires string id and op");
  expectBadRequest(worker.handleLine(R"({"protocol":2,"id":"x","op":"prepare"})"),
                   "unsupported worker protocol version");
}

// Error envelopes use the same JSON escaping rule as successful ones: control characters and quotes in
// the caller's id cannot corrupt the line protocol.
LL_TEST(service_worker_unknown_op_preserves_escaped_id)
{
  ServiceWorker worker;
  const std::string response = worker.handleLine(R"({"protocol":1,"id":"a\"b\\c\nd","op":"bogus"})");
  expectBadRequest(response, "unknown worker op: bogus");
  CHECK(response.find(R"(a\"b\\c\nd)") != std::string::npos);
  const JsonValue root = params::parseJson(response);
  const JsonValue *id = member(root, "id");
  REQUIRE(id != nullptr);
  CHECK(id->string == std::string("a\"b\\c\nd"));
}

// Prepare honors the world crop and generation params, and an identical prepared key is a cache hit.
LL_TEST(service_worker_prepare_applies_crop_params_and_cache)
{
  ServiceWorker worker;
  const std::string request = prepareWithParamsJson(writePointsChart());
  const std::string first = worker.handleLine(request);
  CHECK(responseOk(first));
  CHECK(first.find("\"cached\":false") != std::string::npos);
  CHECK(numberField(params::parseJson(first), "chartNodes") == 4.0);
  const std::string second = worker.handleLine(request);
  CHECK(responseOk(second));
  CHECK(second.find("\"cached\":true") != std::string::npos);
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"m","op":"prepare","chart":"x","method":"bogus"})"),
                   "unknown surface method: bogus");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"c","op":"prepare","chart":"x","crop":[0,0,"x",1]})"),
                   "crop entries must be numbers");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"u","op":"prepare","chart":"x","params":{"mystery":1}})"),
                   "unknown generation parameter: mystery");
}

// The prepared cache is bounded: the fifth distinct key evicts the least recently used first key.
LL_TEST(service_worker_prepare_cache_evicts_oldest)
{
  ServiceWorker worker;
  const std::string chartPath = writePointsChart();
  for (int i = 0; i < 5; ++i)
  {
    const std::string crop = "[" + std::to_string(i * 50) + ",0," + std::to_string(i * 50 + 200) + ",100]";
    CHECK(worker.handleLine(prepareJson(chartPath, crop)).find("\"cached\":false") != std::string::npos);
  }
  const std::string again = worker.handleLine(prepareJson(chartPath, "[0,0,200,100]"));
  CHECK(responseOk(again));
  CHECK(again.find("\"cached\":false") != std::string::npos);
}

// Solve/metrics/export expose the same deterministic surface population; export carries the chart,
// mesh, and extracted synthetic isobaths rather than a naked status object.
LL_TEST(service_worker_solve_metrics_and_export_contract)
{
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(prepareJson(writeContourChart(), "[0,0,1000,1000]"))));
  const std::string solved = worker.handleLine(solveJson("solve"));
  CHECK(metricNumber(solved, "originalNodes") == 12.0);
  CHECK(metricNumber(solved, "totalNodes") == 12.0);
  CHECK(metricNumber(solved, "insertedNodes") == 0.0);
  CHECK(metricNumber(solved, "levels") == 9.0);
  CHECK(metricNumber(solved, "segments") == 19.0);
  const std::string metrics = worker.handleLine(R"({"protocol":1,"id":"metrics","op":"metrics","solve":"r1"})");
  CHECK(metricString(metrics, "params_hash") == metricString(solved, "params_hash"));
  const std::string exported = worker.handleLine(R"({"protocol":1,"id":"export","op":"export","solve":"r1"})");
  CHECK(exported.find("\"surface/naive\"") != std::string::npos);
  CHECK(exported.find("\"map/contours\"") != std::string::npos);
  CHECK(exported.find("\"map/soundings\"") != std::string::npos);
  CHECK(exported.find("\"synthetic/isobaths\"") != std::string::npos);
}

// The default of the service is the product surface. It solves on a cached mesh, the product in one go: the depths and
// the isobaths have to stay those of `leadline densify`, also when a parameter changes on the cached mesh.
LL_TEST(service_worker_default_is_the_product_surface)
{
  const std::string path = writeChannelChart();
  SurfaceParams noBeds;
  noBeds.tension.channelBeds = false;
  const SparseChart chart = readChart(path);
  REQUIRE(buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams()).tin.depth !=
          buildSurface(chart, surface::kDefaultSurfaceMethod, noBeds).tin.depth);
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(R"({"protocol":1,"id":"p","op":"prepare","chart":")" + path + "\"}")));
  SurfaceParams params;
  checkSolveIsProduct(worker, "", path, params);
  params.tension.tensionScale = 5.0;
  params.densify.interval = 2.0;
  checkSolveIsProduct(worker, R"(,"params":{"tension":{"tensionScale":5.0},"densify":{"interval":2.0}})", path, params);
}

// A parameter of the mesh cannot be met by the mesh of the session: the surface has to follow it, not only the hash.
LL_TEST(service_worker_solve_follows_a_parameter_of_the_mesh)
{
  const std::string path = writeChannelChart();
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(R"({"protocol":1,"id":"p","op":"prepare","chart":")" + path + "\"}")));
  SurfaceParams noBeds;
  noBeds.tension.channelBeds = false;
  checkSolveIsProduct(worker, R"(,"params":{"tension":{"channelBeds":false}})", path, noBeds);
  SurfaceParams dense;
  dense.tension.densityFactor = 0.5;
  checkSolveIsProduct(worker, R"(,"params":{"tension":{"densityFactor":0.5}})", path, dense);
  checkSolveIsProduct(worker, "", path, SurfaceParams());
}

// A second prepare on the same mesh brings its own other parameters.
LL_TEST(service_worker_prepare_on_a_cached_mesh_takes_the_new_parameters)
{
  const std::string path = writeChannelChart();
  ServiceWorker worker;
  const std::string prepare = R"({"protocol":1,"id":"p","op":"prepare","chart":")" + path + "\"";
  REQUIRE(responseOk(worker.handleLine(prepare + "}")));
  const std::string again = worker.handleLine(prepare + R"(,"params":{"densify":{"interval":2.0}}})");
  REQUIRE(again.find("\"cached\":true") != std::string::npos);
  SurfaceParams params;
  params.densify.interval = 2.0;
  checkSolveIsProduct(worker, "", path, params);
}

// The recompute of the old viewer has a code path of its own.
LL_TEST(service_worker_recompute_is_the_product_surface)
{
  TensionRecomputeRequest request;
  request.chartPath = writeChannelChart();
  const RecomputeOutput live = TensionRecomputeSession().recompute(request);
  const SurfaceParams params;
  const SparseChart chart = readChart(request.chartPath);
  const SurfaceBuild product = buildSurface(chart, surface::kDefaultSurfaceMethod, params);
  CHECK(live.provenance.paramsHash == params::makeOutputProvenance(surface::kDefaultSurfaceMethod, params).paramsHash);
  REQUIRE(!live.scene.surfaces.empty());
  CHECK(live.scene.surfaces[0].z == drawTin(product.tin, {.undrawn = &product.landMask}).tin.depth);
  WorldPoints drawn;
  for (const Primitive &prim : live.scene.prims)
  {
    if (prim.layer.rfind("synthetic/", 0) == 0)
      drawn.insert(drawn.end(), prim.pts.begin(), prim.pts.end());
  }
  std::sort(drawn.begin(), drawn.end());
  CHECK(worstDifference(drawn, isobathPoints(product, chart)) == 0.0);
}

// The web client draws every method, not only the tension surface: each scene carries the confidence layer.
LL_TEST(service_worker_scene_of_any_method_carries_the_confidence_layer)
{
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(prepareJson(writePocketChart(), "[0,0,3000,1000]"))));
  const std::string solved = worker.handleLine(solveJson("solve"));
  REQUIRE(responseOk(solved));
  const std::string exported = worker.handleLine(R"({"protocol":1,"id":"export","op":"export","solve":"r1"})");
  REQUIRE(exported.find("\"synthetic/assumed\"") != std::string::npos);
  REQUIRE(exported.find("\"synthetic/isobaths\"") != std::string::npos);
  CHECK(segmentsIn(exported, "synthetic/assumed") + segmentsIn(exported, "synthetic/isobaths") ==
        metricNumber(solved, "segments"));
  for (const char *const name : {"_CONFIDENCE", "_SUPPORT", "_EVIDENCE", "_FACE_CONFIDENCE", "_FACE_EVIDENCE"})
    CHECK(exported.find('"' + std::string(name) + '"') != std::string::npos);
}

// Isobaths between charted levels are supported by the chart; without a class of their own all would count as assumed.
LL_TEST(service_worker_tension_isobaths_have_their_evidence)
{
  ServiceWorker worker;
  std::string prepare = prepareJson(writeContourChart(), "[0,0,1000,1000]");
  prepare.replace(prepare.find("naive"), 5, "tension");
  REQUIRE(responseOk(worker.handleLine(prepare)));
  REQUIRE(responseOk(worker.handleLine(solveJson("solve"))));
  const std::string exported = worker.handleLine(R"({"protocol":1,"id":"export","op":"export","solve":"r1"})");
  CHECK(exported.find("\"synthetic/isobaths\"") != std::string::npos);
}

// Per-solve generation params are applied to the copied prepared parameters and are visible in the
// provenance hash without rebuilding the prepared chart.
LL_TEST(service_worker_solve_params_override_changes_provenance_hash)
{
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(prepareJson(writeContourChart(), "[0,0,1000,1000]"))));
  const std::string standard = worker.handleLine(solveJson("standard"));
  const std::string overrideResponse =
      worker.handleLine(solveJson("override", ",\"params\":{\"densify\":{\"interval\":2.5}}"));
  CHECK(responseOk(standard));
  CHECK(responseOk(overrideResponse));
  CHECK(!metricString(standard, "params_hash").empty());
  CHECK(metricString(standard, "params_hash") != metricString(overrideResponse, "params_hash"));
}

// Cancel removes exactly the public solve/prepare entry it names; unknown targets are reported honestly.
LL_TEST(service_worker_cancel_removes_cached_entries)
{
  ServiceWorker worker;
  REQUIRE(responseOk(worker.handleLine(prepareJson(writeContourChart(), "[0,0,1000,1000]"))));
  REQUIRE(responseOk(worker.handleLine(solveJson("solve"))));
  const std::string cancelSolve = worker.handleLine(R"({"protocol":1,"id":"cs","op":"cancel","target":"r1"})");
  CHECK(cancelSolve.find("\"cancelled\":true") != std::string::npos);
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"e","op":"export","solve":"r1"})"), "unknown solve id: r1");
  const std::string cancelMissing = worker.handleLine(R"({"protocol":1,"id":"cm","op":"cancel","target":"none"})");
  CHECK(cancelMissing.find("\"cancelled\":false") != std::string::npos);
  const std::string cancelPrepare = worker.handleLine(R"({"protocol":1,"id":"cp","op":"cancel","target":"p1"})");
  CHECK(cancelPrepare.find("\"cancelled\":true") != std::string::npos);
  expectBadRequest(worker.handleLine(solveJson("after-cancel")), "unknown prepare session: p1");
}

// The worker recompute op accepts the nested public parameter form and returns the same tension
// reconstruction contract as the direct session API.
LL_TEST(service_worker_recompute_roundtrip)
{
  ServiceWorker worker;
  const std::string response = worker.handleLine(recomputeJson(writeContourChart()));
  CHECK(responseOk(response));
  CHECK(response.find("\"maxOriginalDiffM\":0") != std::string::npos);
  CHECK(response.find("\"method\":\"tension\"") != std::string::npos);
  CHECK(response.find("\"originalNodes\":12") != std::string::npos);
  // #288: the cells are a sixth of the spacing of the soundings; it was three vertices at 50 m or more.
  CHECK(response.find("\"freeNodes\":21") != std::string::npos);
  CHECK(response.find("\"holdoutLevel\":18") != std::string::npos);
}

// Recompute request validation names the bad field instead of silently using defaults.
LL_TEST(service_worker_recompute_rejects_bad_request_fields)
{
  ServiceWorker worker;
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"u","op":"recompute","mystery":1})"),
                   "unknown recompute parameter: mystery");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"p","op":"recompute","preset":1})"),
                   "preset must be a string");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"h","op":"recompute","holdout":"18"})"),
                   "holdout must be a number");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"c","op":"recompute","crop":[0,0]})"),
                   "crop must be [x0,y0,x1,y1]");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"pa","op":"recompute","params":[]})"),
                   "params must be a JSON object");
  expectBadRequest(worker.handleLine(R"({"protocol":1,"id":"pt","op":"recompute","params":{"tension":1}})"),
                   "params.tension must be a JSON object");
}

// The stdin/stdout loop skips empty lines and emits exactly one response per non-empty request line.
LL_TEST(service_worker_stream_processes_one_response_per_nonempty_line)
{
  std::istringstream input("\n[]\n{\"protocol\":2,\"id\":\"x\",\"op\":\"prepare\"}\n");
  std::ostringstream output;
  CHECK(leadline::service::runServiceWorker(input, output) == 0);
  std::istringstream lines(output.str());
  std::vector<std::string> responses;
  for (std::string line; std::getline(lines, line);)
  {
    responses.push_back(line);
  }
  REQUIRE(responses.size() == 2);
  CHECK(!responseOk(responses[0]));
  CHECK(!responseOk(responses[1]));
}
