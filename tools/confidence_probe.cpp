// #257 confidence_probe: how well the confidence of a place tells the error of the depth there.
//
// Without --hide: one FACE row per water triangle of the product surface, evidence and confidence at the centroid.
// With --hide K: every K-th sounding is taken off the chart (fold F of K), the surface and the evidence are built from
// what is left, and one HIDDEN row per sounding gives the error of the surface there. Soundings on the same spot go
// together, one on a charted line is not scored: the chart would still hold its depth.
//
// With --rows pockets: one POCKET row per product face where the chart's own TIN is flat between charted lines.
//
// usage: confidence_probe --chart C [--hide K --fold F] [--rows pockets|moved]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "geomorph/depth_evidence.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;

double rangeOf(const TinField &tin, int f)
{
  if (f < 0)
    return -1.0;
  const Triangle &t = tin.ct.mesh.triangles[f];
  const auto [lo, hi] = std::minmax({tin.depth[t.a], tin.depth[t.b], tin.depth[t.c]});
  return hi - lo;
}

double slopeOf(const TinField &tin, int f, const Quantizer &q)
{
  if (f < 0)
    return -1.0;
  const Triangle &t = tin.ct.mesh.triangles[f];
  const Point a = tin.ct.mesh.vertices[t.a], b = tin.ct.mesh.vertices[t.b], c = tin.ct.mesh.vertices[t.c];
  const double ux = q.toWorldX(b.x) - q.toWorldX(a.x), uy = q.toWorldY(b.y) - q.toWorldY(a.y);
  const double vx = q.toWorldX(c.x) - q.toWorldX(a.x), vy = q.toWorldY(c.y) - q.toWorldY(a.y);
  const double zu = tin.depth[t.b] - tin.depth[t.a], zv = tin.depth[t.c] - tin.depth[t.a];
  const double det = ux * vy - uy * vx;
  return std::hypot((zu * vy - zv * uy) / det, (zv * ux - zu * vx) / det);
}

// The contour interval around a depth, the nearest one past the ladder, 0 without two levels.
double intervalOf(const std::vector<double> &levels, double z)
{
  if (levels.size() < 2)
    return 0.0;
  const auto up = std::upper_bound(levels.begin() + 1, levels.end() - 1, z);
  return *up - *(up - 1);
}

void writeFaces(const SparseChart &chart)
{
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, {});
  const ConfidenceField field(chart);
  const DepthEvidenceMap map(chart);
  const Quantizer q = quantizerFromChart(chart);
  int hint = 0;
  const ConfidenceLayer layer = field.layer(s.tin, chart.land);
  const std::vector<char> &limited = s.tin.limited;
  std::puts("FACE x0 y0 x1 y1 x2 y2 z0 z1 z2 class width sounding isobath limited evidence confidence");
  for (std::size_t f = 0; f < s.tin.ct.mesh.triangles.size(); ++f)
  {
    if (pointInLand(chart.land, faceCentroid(s.tin, static_cast<int>(f))))
      continue;
    const Triangle &t = s.tin.ct.mesh.triangles[f];
    std::array<double, 2> c{};
    std::printf("FACE");
    for (const int v : {t.a, t.b, t.c})
    {
      const Point p = s.tin.ct.mesh.vertices[v];
      c[0] += static_cast<double>(p.x) / 3.0, c[1] += static_cast<double>(p.y) / 3.0;
      std::printf(" %.1f %.1f", q.toWorldX(p.x), q.toWorldY(p.y));
    }
    const DepthEvidence e = map.at(c, c, hint);
    std::printf(" %.2f %.2f %.2f %d %.1f %.1f %.1f %d %d %.4f\n", s.tin.depth[t.a], s.tin.depth[t.b], s.tin.depth[t.c],
                static_cast<int>(e.ground), e.widthM, e.soundingM, e.isobathM,
                !limited.empty() && (limited[t.a] || limited[t.b] || limited[t.c]) ? 1 : 0,
                static_cast<int>(layer.faces[f].evidence), layer.faces[f].value);
  }
}

// The class of #257 stated without the evidence map: a triangle of the chart's own TIN, soundings included, whose three
// corners lie on charted lines of one level. The chart gives no depth inside it. One POCKET row per product face there.
void writePockets(const SparseChart &chart)
{
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, {});
  const ConfidenceField field(chart);
  const ConfidenceLayer layer = field.layer(s.tin, chart.land);
  const CdtInput in = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(in.nodes, in.constraints), in.depth);
  const Dcel dcel = buildDcel(base.ct);
  const Quantizer q = quantizerFromChart(chart);
  std::set<Key> sounded;
  for (const Sounding &p : chart.soundings)
    sounded.insert({p.pos.x, p.pos.y});
  int hint = 0;
  for (std::size_t f = 0; f < s.tin.ct.mesh.triangles.size(); ++f)
  {
    const Point c = faceCentroid(s.tin, static_cast<int>(f));
    const int bf = pointInLand(chart.land, c) ? -1 : locateFace(dcel, c, hint);
    if (bf < 0)
      continue;
    hint = bf;
    double widest = 0.0;
    bool sounding = false;
    const Triangle &t = base.ct.mesh.triangles[bf];
    const std::array<int, 3> v{t.a, t.b, t.c};
    for (int i = 0; i < 3; ++i)
    {
      const Point a = base.ct.mesh.vertices[v[i]], b = base.ct.mesh.vertices[v[(i + 1) % 3]];
      const Point o = base.ct.mesh.vertices[v[(i + 2) % 3]];
      const double ux = double(a.x - o.x), uy = double(a.y - o.y), wx = double(b.x - o.x), wy = double(b.y - o.y);
      widest = std::max(widest, std::atan2(std::abs(ux * wy - uy * wx), ux * wx + uy * wy) * 57.29577951308232);
      sounding |= sounded.count({o.x, o.y}) > 0;
    }
    if (rangeOf(base, bf) != 0.0 || sounding)
      continue;
    std::printf("POCKET %.1f %.1f %.4f %d %.1f\n", q.toWorldX(c.x), q.toWorldY(c.y), layer.faces[f].value,
                static_cast<int>(layer.faces[f].evidence), widest);
  }
}

// #267 takes hollows and humps without a charted depth out of the surface. One MOVED row per water face whose corners
// it moves by more than 5 cm: the largest move, the depth, confidence, class and distances at the centroid.
void writeMoved(const SparseChart &chart)
{
  SurfaceParams plain{};
  plain.tension.limitExtrema = false;
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, {});
  const SurfaceBuild before = buildSurface(chart, surface::kDefaultSurfaceMethod, plain);
  const ConfidenceLayer layer = ConfidenceField(chart).layer(s.tin, chart.land);
  const DepthEvidenceMap map(chart);
  const Quantizer q = quantizerFromChart(chart);
  if (s.tin.depth.size() != before.tin.depth.size())
    std::puts("MESHES DIFFER");
  int hint = 0;
  for (std::size_t f = 0; f < s.tin.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = s.tin.ct.mesh.triangles[f];
    double move = 0.0;
    for (const auto v : {t.a, t.b, t.c})
      move = std::max(move, std::abs(s.tin.depth.at(v) - before.tin.depth.at(v)));
    if (move <= 0.05 || layer.faces[f].evidence == EvidenceClass::Land)
      continue;
    const Point c = faceCentroid(s.tin, static_cast<int>(f));
    const std::array<double, 2> g{static_cast<double>(c.x), static_cast<double>(c.y)};
    const DepthEvidence e = map.at(g, g, hint);
    std::printf("MOVED %.1f %.1f %.2f %.2f %.4f %d %.1f %.1f\n", q.toWorldX(c.x), q.toWorldY(c.y), move,
                s.tin.depth[t.a], layer.faces[f].value, static_cast<int>(layer.faces[f].evidence), e.soundingM,
                e.isobathM);
  }
}

void hideSoundings(SparseChart chart, std::size_t every, std::size_t fold)
{
  std::set<Key> onLine;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      onLine.insert({s.a.x, s.a.y}), onLine.insert({s.b.x, s.b.y});
  for (const Wall &w : chart.walls)
    for (const Point p : w.line)
      onLine.insert({p.x, p.y});
  std::map<Key, double> spots;
  for (const Sounding &s : chart.soundings)
    if (s.role == SoundingRole::Cartographic && !onLine.count({s.pos.x, s.pos.y}))
      spots.emplace(Key{s.pos.x, s.pos.y}, s.depth);
  std::map<Key, double> hidden;
  std::size_t seen = 0;
  for (const auto &[p, z] : spots)
    if (seen++ % every == fold)
      hidden.emplace(p, z);
  std::erase_if(chart.soundings, [&](const Sounding &s) { return hidden.count({s.pos.x, s.pos.y}) > 0; });
  const SurfaceBuild s = buildSurface(chart, surface::kDefaultSurfaceMethod, {});
  const ConfidenceField field(chart);
  const DepthEvidenceMap map(chart);
  const Dcel dcel = buildDcel(s.tin.ct);
  const CdtInput baseIn = cdtInputFromChart(chart);
  const TinField base = buildTinField(delaunayConstrained(baseIn.nodes, baseIn.constraints), baseIn.depth);
  const Dcel baseDcel = buildDcel(base.ct);
  const Quantizer q = quantizerFromChart(chart);
  std::vector<double> levels = strip_detail::ladderLevels(chart);
  std::sort(levels.begin(), levels.end());
  int hint = 0;
  for (const auto &[key, z] : hidden)
  {
    const Point p{key.first, key.second};
    const int f = locateFace(dcel, p, 0);
    if (f < 0)
      continue;
    const std::array<double, 2> g{static_cast<double>(p.x), static_cast<double>(p.y)};
    const double built = baryDepth(s.tin, f, p);
    const DepthEvidence e = map.at(g, g, hint);
    const int bf = locateFace(baseDcel, p, 0);
    const double p1 = bf < 0 ? built : baryDepth(base, bf, p);
    std::printf("HIDDEN %.1f %.1f %.2f %.2f %d %.1f %.1f %.1f %.4f", q.toWorldX(p.x), q.toWorldY(p.y), z, built,
                static_cast<int>(e.ground), e.widthM, e.soundingM, e.isobathM, field.atGrid(s.tin, f, g, built));
    std::printf(" %.2f %.5f %.5f %.2f %.2f %.1f %d %.2f\n", p1, slopeOf(base, bf, q), slopeOf(s.tin, f, q),
                rangeOf(base, bf), e.stepM, field.referenceWidthM(),
                static_cast<int>(field.at(s.tin, f, g, built).evidence), intervalOf(levels, built));
  }
}

} // namespace

int main(int argc, char **argv)
{
  const char *path = nullptr;
  std::size_t every = 0, fold = 0;
  bool pockets = false, moved = false;
  for (int i = 1; i + 1 < argc; i += 2)
  {
    if (!std::strcmp(argv[i], "--chart"))
      path = argv[i + 1];
    else if (!std::strcmp(argv[i], "--hide"))
      every = static_cast<std::size_t>(std::atoi(argv[i + 1]));
    else if (!std::strcmp(argv[i], "--fold"))
      fold = static_cast<std::size_t>(std::atoi(argv[i + 1]));
    else if (!std::strcmp(argv[i], "--rows"))
      pockets = !std::strcmp(argv[i + 1], "pockets"), moved = !std::strcmp(argv[i + 1], "moved");
  }
  if (!path)
    return std::fprintf(stderr, "usage: %s --chart C [--hide K --fold F] [--rows pockets|moved]\n", argv[0]), 2;
  const SparseChart chart = readChart(path);
  every     ? hideSoundings(chart, every, fold)
  : pockets ? writePockets(chart)
  : moved   ? writeMoved(chart)
            : writeFaces(chart);
  return 0;
}
