// #288: corners of the isobaths of a built surface, those near a break of a source isobath counted apart.
//
// usage: isobath_corners CHART [--step M] [--max M] [--list] [--limit N] [--dump FILE] [--naive] [surface flags of
// `leadline densify`]
//   Levels are the whole multiples of --step (10) down to --max (200). --limit N: exit 1 with more than N corners
//   without a charted ground. --dump: the mesh and the corners as text for a picture.
#include "validate/isobath_corners.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "params/param_schema.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chart;
  std::string dump;
  double step = 10.0;
  double max = 200.0;
  int limit = -1;
  bool list = false;
  bool naive = false;
  SurfaceParams params;
};

bool parseSurfaceFlag(int argc, char **argv, int &i, Args &a)
{
  const std::string value = i + 1 < argc ? argv[i + 1] : "";
  const params::CliParamResult r = params::applySurfaceCliParam(a.params, argv[i], i + 1 < argc ? &value : nullptr);
  i += r.consumedValue ? 1 : 0;
  return r.matched && r.ok;
}

bool parse(int argc, char **argv, Args &a)
{
  if (argc < 2)
    return false;
  a.chart = argv[1];
  for (int i = 2; i < argc; ++i)
  {
    const std::string flag = argv[i];
    const bool more = i + 1 < argc;
    if (flag == "--list")
      a.list = true;
    else if (flag == "--naive")
      a.naive = true;
    else if (flag == "--step" && more)
      a.step = std::atof(argv[++i]);
    else if (flag == "--max" && more)
      a.max = std::atof(argv[++i]);
    else if (flag == "--limit" && more)
      a.limit = std::atoi(argv[++i]);
    else if (flag == "--dump" && more)
      a.dump = argv[++i];
    else if (!parseSurfaceFlag(argc, argv, i, a))
      return false;
  }
  return a.step > 0.0;
}

const char *nameOf(CornerGround g)
{
  return g == CornerGround::None ? "none" : (g == CornerGround::SourceBreak ? "source_break" : "source_line");
}

// What the mesh is made of: s a sounding, l a vertex of a charted line, b a bed, f a free vertex.
std::vector<char> kinds(const SurfaceBuild &s)
{
  std::vector<char> out(s.input.nodes.size(), 'f');
  std::fill(out.begin(), out.begin() + s.originalNodeCount, 's');
  for (const ConstraintSegment &c : s.input.constraints)
    out[static_cast<std::size_t>(c.u)] = out[static_cast<std::size_t>(c.v)] = 'l';
  for (std::size_t i = static_cast<std::size_t>(s.originalNodeCount); i < s.bedNode.size(); ++i)
    out[i] = s.bedNode[i] != 0 ? 'b' : out[i];
  return out;
}

bool dump(const Args &a, const SparseChart &chart, const SurfaceBuild &s, const Quantizer &q,
          const IsobathCornerReport &r)
{
  std::FILE *out = std::fopen(a.dump.c_str(), "w");
  if (out == nullptr)
    return false;
  const Triangulation &mesh = s.tin.ct.mesh;
  const std::vector<char> kind = kinds(s);
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    std::fprintf(out, "v %.3f %.3f %.6f %c %d\n", q.toWorldX(mesh.vertices[i].x), q.toWorldY(mesh.vertices[i].y),
                 s.tin.depth[i], i < kind.size() ? kind[i] : 'f',
                 i < s.tin.limited.size() ? static_cast<int>(s.tin.limited[i]) : 0);
  for (const Contour &c : chart.contours)
    for (const Segment &e : c.segments)
      std::fprintf(out, "s %g %.3f %.3f %.3f %.3f\n", c.level, q.toWorldX(e.a.x), q.toWorldY(e.a.y), q.toWorldX(e.b.x),
                   q.toWorldY(e.b.y));
  for (std::size_t i = 0; i < mesh.triangles.size(); ++i)
    if (i >= s.landMask.size() || !s.landMask[i])
      std::fprintf(out, "f %d %d %d\n", mesh.triangles[i].a, mesh.triangles[i].b, mesh.triangles[i].c);
  for (const IsobathCorner &c : r.corners)
    std::fprintf(out, "c %g %.1f %.1f %.1f %s\n", c.level, c.turnDeg, c.at.x, c.at.y, nameOf(c.ground));
  return std::fclose(out) == 0;
}

// 90 % by length of the angle between the two faces of an edge, for edges within 50 m of the shore and past 400 m.
void reportKinks(const SurfaceBuild &s, const SparseChart &chart, const Quantizer &q)
{
  const Triangulation &mesh = s.tin.ct.mesh;
  std::vector<WorldPoint2> shore;
  for (const LandArea &area : chart.land)
    for (const Segment &e : area.boundary)
      shore.push_back({q.toWorldX(e.a.x), q.toWorldY(e.a.y)});
  std::map<std::pair<int, int>, std::vector<std::array<double, 3>>> normals;
  const auto at = [&](int i)
  { return std::array<double, 3>{q.toWorldX(mesh.vertices[i].x), q.toWorldY(mesh.vertices[i].y), s.tin.depth[i]}; };
  for (std::size_t f = 0; f < mesh.triangles.size(); ++f)
  {
    if (f < s.landMask.size() && s.landMask[f])
      continue;
    const Triangle &t = mesh.triangles[f];
    const auto a = at(t.a), b = at(t.b), c = at(t.c);
    const double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2], vx = c[0] - a[0], vy = c[1] - a[1],
                 vz = c[2] - a[2];
    std::array<double, 3> n{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
    const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (double &x : n)
      x /= len;
    for (const auto &e : {std::minmax(t.a, t.b), std::minmax(t.b, t.c), std::minmax(t.c, t.a)})
      normals[{e.first, e.second}].push_back(n);
  }
  std::array<std::vector<std::pair<double, double>>, 2> kink;
  for (const auto &[e, n] : normals)
  {
    if (n.size() != 2)
      continue;
    const auto a = at(e.first), b = at(e.second);
    double far = 1e18;
    for (const WorldPoint2 &p : shore)
      far = std::min(far, std::hypot(p.x - (a[0] + b[0]) / 2, p.y - (a[1] + b[1]) / 2));
    const double dot = n[0][0] * n[1][0] + n[0][1] * n[1][1] + n[0][2] * n[1][2];
    const double deg = std::acos(std::clamp(dot, -1.0, 1.0)) * 180.0 / 3.14159265358979323846;
    if (far <= 50.0 || far > 400.0)
      kink[far <= 50.0 ? 0 : 1].push_back({deg, std::hypot(b[0] - a[0], b[1] - a[1])});
  }
  for (auto &k : kink)
  {
    std::sort(k.begin(), k.end());
    double sum = 0.0, seen = 0.0, value = 0.0;
    for (const auto &x : k)
      sum += x.second;
    for (const auto &x : k)
      if ((seen += x.second) <= 0.9 * sum)
        value = x.first;
    std::printf(" kink_%s=%.1f", &k == &kink[0] ? "shore" : "open", value);
  }
}

// How far a sounding stands out of the plane through the vertices 30 to 110 m around it, metres of depth.
void reportSoundings(const SurfaceBuild &s, const SparseChart &chart, const Quantizer &q)
{
  std::map<std::pair<std::int64_t, std::int64_t>, std::vector<std::array<double, 3>>> cell;
  const auto cellOf = [](double x) { return static_cast<std::int64_t>(std::floor(x / 110.0)); };
  for (std::size_t i = 0; i < s.input.nodes.size(); ++i)
  {
    const double x = q.toWorldX(s.input.nodes[i].x), y = q.toWorldY(s.input.nodes[i].y);
    cell[{cellOf(x), cellOf(y)}].push_back({x, y, s.tin.depth[i]});
  }
  std::vector<double> off;
  for (const Sounding &snd : chart.soundings)
  {
    const double x = q.toWorldX(snd.pos.x), y = q.toWorldY(snd.pos.y);
    double n = 0, sx = 0, sy = 0, sz = 0, xx = 0, xy = 0, yy = 0, xz = 0, yz = 0;
    for (int i = -1; i <= 1; ++i)
      for (int j = -1; j <= 1; ++j)
      {
        const auto it = cell.find({cellOf(x) + i, cellOf(y) + j});
        for (std::size_t k = 0; it != cell.end() && k < it->second.size(); ++k)
        {
          const double u = it->second[k][0] - x, v = it->second[k][1] - y, z = it->second[k][2];
          const double d = std::hypot(u, v);
          if (d < 30.0 || d > 110.0)
            continue;
          n += 1, sx += u, sy += v, sz += z, xx += u * u, xy += u * v, yy += v * v, xz += u * z, yz += v * z;
        }
      }
    const double det = n * (xx * yy - xy * xy) - sx * (sx * yy - xy * sy) + sy * (sx * xy - xx * sy);
    if (n >= 6 && std::abs(det) > 1e-6)
      off.push_back(
          std::abs(snd.depth - (sz * (xx * yy - xy * xy) - sx * (xz * yy - xy * yz) + sy * (xz * xy - xx * yz)) / det));
  }
  std::sort(off.begin(), off.end());
  if (!off.empty())
    std::printf(" sounding_off=%.2f/%.2f/%.1f", off[off.size() / 2], off[off.size() * 9 / 10], off.back());
}

int report(const IsobathCornerReport &r, const Args &a)
{
  std::map<CornerGround, std::map<int, int>> n;
  for (const IsobathCorner &c : r.corners)
  {
    for (int deg : {30, 45, 60, 90})
      n[c.ground][deg] += c.turnDeg >= deg ? 1 : 0;
    if (a.list && c.ground == CornerGround::None)
      std::printf("corner level=%g turn=%.0f at=(%.0f,%.0f)\n", c.level, c.turnDeg, c.at.x, c.at.y);
  }
  std::printf("km=%.0f", r.lengthM / 1000.0);
  for (CornerGround g : {CornerGround::None, CornerGround::SourceBreak, CornerGround::SourceLine})
    std::printf(" %s=%d/%d/%d/%d", nameOf(g), n[g][30], n[g][45], n[g][60], n[g][90]);
  std::printf("\n");
  return a.limit >= 0 && n[CornerGround::None][30] > a.limit ? 1 : 0;
}

} // namespace

int main(int argc, char **argv)
{
  Args a;
  if (!parse(argc, argv, a))
    return std::fprintf(stderr,
                        "usage: %s CHART [--step M] [--max M] [--list] [--limit N] [--dump FILE] [--naive] [surface "
                        "flags]\n",
                        argv[0]),
           2;
  const SparseChart chart = readChart(a.chart);
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const SurfaceBuild s =
      buildSurface(chart, a.naive ? surface::SurfaceMethod::Naive : surface::SurfaceMethod::Tension, a.params);
  std::vector<double> levels;
  for (int k = 1; k * a.step <= a.max; ++k)
    levels.push_back(k * a.step);
  IsoBreakField field;
  field.build(isoLevelSegmentsFromChart(chart, q));
  const IsobathCornerReport r = findIsobathCorners(contourLevelsMasked(s.tin, levels, s.landMask), q, field);
  if (!a.dump.empty() && !dump(a, chart, s, q, r))
    return std::perror(a.dump.c_str()), 2;
  std::printf("%s nodes=%zu ", a.chart.substr(a.chart.find_last_of('/') + 1).c_str(), s.input.nodes.size());
  reportKinks(s, chart, q);
  reportSoundings(s, chart, q);
  std::printf(" ");
  return report(r, a);
}
