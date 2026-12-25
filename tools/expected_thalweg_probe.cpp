// #118 expected_thalweg_probe: the lines of the product output `<out>.iso.thalwegs` without building the surface.
//
// usage: expected_thalweg_probe --chart <file.chart> --out <lines.txt> [--tin <tin.txt>]
// --tin: the chart triangulation as charted, for tools/check_thalwegs.py: counts, then "x y depth", then corners,
// then the sides that lie on charted lines, "u v coast".

#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>

#include "chart_reader.h"
#include "geomorph/expected_thalweg.h"
#include "geomorph/isobath_channels.h"
#include "stage4.h"

using namespace leadline;

static void writeTin(const char *path, const TinField &base)
{
  std::ofstream out(path);
  out.precision(12);
  out << base.ct.mesh.vertices.size() << " " << base.ct.mesh.triangles.size() << "\n";
  for (std::size_t v = 0; v < base.depth.size(); ++v)
  {
    out << base.ct.mesh.vertices[v].x << " " << base.ct.mesh.vertices[v].y << " " << base.depth[v] << "\n";
  }
  for (const Triangle &t : base.ct.mesh.triangles)
  {
    out << t.a << " " << t.b << " " << t.c << "\n";
  }
  for (const ConstraintSegment &c : base.ct.constrained)
  {
    out << c.u << " " << c.v << " " << (c.wall ? 1 : 0) << "\n";
  }
}

int main(int argc, char **argv)
{
  if ((argc != 5 && argc != 7) || std::strcmp(argv[1], "--chart") != 0 || std::strcmp(argv[3], "--out") != 0)
  {
    std::fprintf(stderr, "usage: %s --chart C --out A [--tin T]\n", argv[0]);
    return 2;
  }
  const SparseChart chart = readChart(argv[2]);
  const TinField base = buildMeshFromChart(chart).tin;
  if (argc == 7)
  {
    writeTin(argv[6], base);
  }
  IsobathPairParams params;
  params.channelsOnly = true;
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart, params);
  const auto start = std::chrono::steady_clock::now();
  const std::vector<ThalwegLine> lines = findThalwegs(chart, base, pairs);
  const std::chrono::duration<double, std::milli> spent = std::chrono::steady_clock::now() - start;
  int count[3] = {0, 0, 0};
  int joined = 0;
  for (const ThalwegLine &l : lines)
  {
    ++count[static_cast<int>(l.rank)];
    joined += l.joins >= 0 ? 1 : 0;
  }
  std::ofstream out(argv[4]);
  writeThalwegs(out, chart, lines);
  std::printf("THALWEGS channel %d main %d branch %d joined %d ms %.0f\n", count[0], count[1], count[2], joined,
              spent.count());
  return out ? 0 : 1;
}
