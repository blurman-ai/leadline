// What the squares of tools/film/methods.py are drawn from: runs of the product library, in metres, as JSON on stdout.
// methods mesh CHART x0 y0 x1 y1    the triangles of the chart and the solved mesh in a box
// methods axis CHART x0 y0 x1 y1    the triangles of the chart and the middle of every channel in a box
// it
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/channel_middle.h"
#include "geomorph/chart_forms.h"
#include "geomorph/skeleton.h"
#include "interpolate/sample.h"

using namespace leadline;

namespace
{

struct Box
{
  double x0, y0, x1, y1;
  [[nodiscard]] bool has(double x, double y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

void putTin(const char *name, const TinField &tin, const SparseChart &chart, const Box &b)
{
  std::printf("\"%s\":[", name);
  const char *sep = "";
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const int id[3] = {t.a, t.b, t.c};
    double p[3][3];
    bool in = false;
    for (int k = 0; k < 3; ++k)
    {
      const Point &v = tin.ct.mesh.vertices[static_cast<std::size_t>(id[k])];
      p[k][0] = static_cast<double>(v.x) / chart.scaleX;
      p[k][1] = static_cast<double>(v.y) / chart.scaleY;
      p[k][2] = tin.depth[static_cast<std::size_t>(id[k])];
      in = in || b.has(p[k][0], p[k][1]);
    }
    if (!in)
      continue;
    std::printf("%s[[%.3f,%.3f,%.4f],[%.3f,%.3f,%.4f],[%.3f,%.3f,%.4f]]", sep, p[0][0], p[0][1], p[0][2], p[1][0],
                p[1][1], p[1][2], p[2][0], p[2][1], p[2][2]);
    sep = ",\n";
  }
  std::printf("]");
}

void putLine(const std::vector<Point> &line, const SparseChart &chart)
{
  std::printf("[");
  for (std::size_t i = 0; i < line.size(); ++i)
    std::printf("%s[%.3f,%.3f]", i == 0 ? "" : ",", static_cast<double>(line[i].x) / chart.scaleX,
                static_cast<double>(line[i].y) / chart.scaleY);
  std::printf("]");
}

void axis(const SparseChart &chart, const TinField &base, const Box &b)
{
  const ChartForms forms = classifyChart(base, chart);
  std::printf(",\n\"channels\":[");
  const char *sep = "";
  for (const IsobathPair &pair : forms.channels)
  {
    const std::vector<Point> middle = channelMiddle(pair).at;
    bool in = false;
    for (const Point &p : middle)
      in = in || b.has(static_cast<double>(p.x) / chart.scaleX, static_cast<double>(p.y) / chart.scaleY);
    if (!in)
      continue;
    std::printf("%s{\"level\":%g,\"lengthM\":%.0f,\"widthM\":%.0f,\"deeper\":%d,\"middle\":", sep, pair.level,
                pair.lengthM, pair.meanWidthM, pair.interior == PairInterior::Deeper ? 1 : 0);
    putLine(middle, chart);
    std::printf(",\"ring\":");
    putLine(pair.ring, chart);
    std::printf("}");
    sep = ",\n";
  }
  std::printf("]");
}

void deepAxis(const SparseChart &chart)
{
  const auto segments = pruneSkeletonComponents(thalwegFromChart(chart), 20.0 * chart.scaleX);
  const auto lines = skeletonPolylines(segments, 2.0 * chart.scaleX);
  std::printf(",\n\"thalwegs\":[");
  const char *separator = "";
  for (const auto &line : lines)
  {
    std::printf("%s", separator);
    putLine(line, chart);
    separator = ",\n";
  }
  std::printf("]");
}

} // namespace

int main(int argc, char **argv)
{
  const std::string mode = argc > 1 ? argv[1] : "";
  if (argc != 7 || (mode != "mesh" && mode != "axis"))
    return 2;
  const SparseChart chart = readChart(argv[2]);
  // The film chart overlays use local projected metres with a zero origin.
  if (chart.originX != 0 || chart.originY != 0)
    return 2;
  const Box b{std::stod(argv[3]), std::stod(argv[4]), std::stod(argv[5]), std::stod(argv[6])};
  const SurfaceBuild base = buildSurface(chart, surface::SurfaceMethod::Naive, {});
  std::printf("{");
  putTin("chart", base.tin, chart, b);
  if (mode == "axis")
  {
    axis(chart, base.tin, b);
    deepAxis(chart);
  }
  else
  {
    const SurfaceBuild solved = buildSurface(chart, surface::SurfaceMethod::Tension, {});
    std::printf(",\n");
    putTin("mesh", solved.tin, chart, b);
  }
  std::printf("}\n");
  return 0;
}
