#include "routing/passability.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "tin_build.h"
#include "tin_face.h"

namespace leadline::routing
{

PassabilityStatus classifyPassability(double effectiveDepthM, double confidence, const PassabilityParams &params)
{
  const double clearance = effectiveDepthM - params.draftM - params.ukcMarginM;
  if (clearance < 0.0)
    return PassabilityStatus::NoGo;
  return confidence < params.lowConfCutoff ? PassabilityStatus::Caution : PassabilityStatus::Go;
}

namespace
{

std::array<double, 2> gridPoint(const Point &p) { return {static_cast<double>(p.x), static_cast<double>(p.y)}; }

double minCornerDepth(const TinField &tin, int face)
{
  const std::array<double, 3> z = faceDepths(tin, face);
  return std::min({z[0], z[1], z[2]});
}

// A zero-area face is the degenerate wall face: it has no interior to appraise.
bool degenerateFace(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const __int128 cross =
      static_cast<__int128>(b.x - a.x) * (c.y - a.y) - static_cast<__int128>(b.y - a.y) * (c.x - a.x);
  return cross == 0;
}

std::optional<double> enclosingDepareZmin(const SparseChart &chart, Point centroid)
{
  std::optional<double> zmin;
  for (const DeparePolygon &poly : chart.depare)
  {
    if (!boundaryContainsPoint(poly.boundary, static_cast<double>(centroid.x), static_cast<double>(centroid.y)))
      continue;
    zmin = zmin.has_value() ? std::min(*zmin, poly.zmin) : std::optional<double>(poly.zmin);
  }
  return zmin;
}

// The field the cut was set on (#173) and the one of the map (#257).
struct FaceFields
{
  FaceFields(const SparseChart &chart, const SurfaceBuild &built)
      : distance(chart, built.input, built.originalNodeCount), map(chart)
  {
  }

  DistanceConfidence distance;
  ConfidenceField map;
};

// Minimum value of a field over the face's three corners and its centroid (#173).
template <typename Field> double faceConfidence(const Field &field, const TinField &tin, int face)
{
  const P1Triangle tri = faceTriangle(tin, face);
  double c = field.atGrid(tin, face, gridPoint(tri.a), tri.za);
  c = std::min(c, field.atGrid(tin, face, gridPoint(tri.b), tri.zb));
  c = std::min(c, field.atGrid(tin, face, gridPoint(tri.c), tri.zc));
  const Point mid = centroid(tri);
  c = std::min(c, field.atGrid(tin, face, gridPoint(mid), baryDepth(tin, face, mid)));
  return std::clamp(c, 0.0, 1.0);
}

struct EvalContext
{
  const TinField *tin = nullptr;
  const SparseChart *chart = nullptr;
  const PassabilityParams *params = nullptr;
  const FaceFields *confidence = nullptr;
  const std::vector<bool> *landMask = nullptr;
};

bool blockedFace(const EvalContext &ctx, int face)
{
  const std::vector<bool> &land = *ctx.landMask;
  if (face < 0 || face >= static_cast<int>(land.size()))
    return true;
  return land[static_cast<std::size_t>(face)] || degenerateFace(*ctx.tin, face);
}

FacePassability evaluateFace(const EvalContext &ctx, int face, bool rawChart)
{
  FacePassability out;
  if (blockedFace(ctx, face))
    return out;
  const TinField &tin = *ctx.tin;
  double depth = minCornerDepth(tin, face);
  if (rawChart)
  {
    const std::optional<double> band = enclosingDepareZmin(*ctx.chart, centroid(faceTriangle(tin, face)));
    if (band.has_value())
      depth = *band;
  }
  out.effectiveDepthM = depth;
  const double onMap = ctx.confidence == nullptr ? 1.0 : faceConfidence(ctx.confidence->map, tin, face);
  out.confidence =
      ctx.confidence == nullptr ? 1.0 : std::min(onMap, faceConfidence(ctx.confidence->distance, tin, face));
  out.clearanceM = depth - ctx.params->draftM - ctx.params->ukcMarginM;
  out.status = classifyPassability(depth, out.confidence, *ctx.params);
  if (out.status == PassabilityStatus::Go && onMap < kSureConfidence)
    out.status = PassabilityStatus::Caution; // not green on the map
  return out;
}

void fillFaces(PassabilityField &field, const EvalContext &ctx, bool rawChart)
{
  field.faces.resize(field.tin.ct.mesh.triangles.size());
  for (int f = 0; f < static_cast<int>(field.faces.size()); ++f)
    field.faces[static_cast<std::size_t>(f)] = evaluateFace(ctx, f, rawChart);
}

void buildRawField(PassabilityField &out, const SparseChart &chart)
{
  const CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  out.tin = buildTinField(std::move(ct), in.depth);
  out.landMask = shoreFaceMask(out.tin, chart);
}

// Builds the mode surface; returns the confidence that must stay alive for the appraisal
// (Advisory only, null otherwise).
std::unique_ptr<FaceFields> buildSolvedField(PassabilityField &out, const SparseChart &chart, AppraisalMode mode,
                                             const SurfaceParams &surfaceParams)
{
  const surface::SurfaceMethod method =
      mode == AppraisalMode::Naive ? surface::SurfaceMethod::Naive : surface::kDefaultSurfaceMethod;
  SurfaceBuild built = buildSurface(chart, method, surfaceParams);
  out.tin = std::move(built.tin);
  out.landMask = shoreFaceMask(out.tin, chart); // the mask of the build is the one for isobaths
  if (mode != AppraisalMode::Advisory)
    return nullptr;
  out.channelAxes = std::move(built.channelAxes);
  return std::make_unique<FaceFields>(chart, built);
}

} // namespace

PassabilityField appraiseChart(const SparseChart &chart, AppraisalMode mode, const PassabilityParams &params,
                               const SurfaceParams &surfaceParams)
{
  PassabilityField out;
  out.mode = mode;
  out.quant = quantizerFromChart(chart);
  std::unique_ptr<FaceFields> held;
  if (mode == AppraisalMode::RawChart)
    buildRawField(out, chart);
  else
    held = buildSolvedField(out, chart, mode, surfaceParams);
  out.dcel = buildDcel(out.tin.ct);
  const EvalContext ctx{&out.tin, &chart, &params, held.get(), &out.landMask};
  fillFaces(out, ctx, mode == AppraisalMode::RawChart);
  return out;
}

} // namespace leadline::routing
