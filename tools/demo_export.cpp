// #259 demo_export: everything the demo film draws, taken from the product code. Nothing is computed for looks here.
//
// Three surfaces of one chart: the plain triangulation (`naive`), the product without channel beds (`off`) and the
// product (`on`), and the last once more with its curved faces cut into flat ones, as the product draws them (`drawn`).
// For each: vertices (chart metres, depth positive down), faces with a flag for land (centroid inside
// LNDARE), and the edges that join the two walls of a channel. The outermost channels are the count of channel_bed_lab;
// the channels inside them (a deeper isobath on both sides) are listed too.
//
// usage: demo_export CHART OUT.txt
#include <cstdio>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "geomorph/channel_bed.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "interpolate/curved_tin.h"
#include "land_mask.h"

using namespace leadline;

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;
using EdgeKey = std::pair<Key, Key>;

struct WallEdge
{
  int u = 0;
  int v = 0;
  double level = 0.0;
  bool outer = false; // of an outermost channel: the count of channel_bed_lab
};

// Edges of the mesh from one wall of the channel to the other, inside its water.
void addWallEdges(const Triangulation &mesh, const IsobathPair &channel, std::set<EdgeKey> &seen,
                  std::vector<WallEdge> &out)
{
  std::map<Key, int> bank;
  std::vector<AreaIndex::Edge> boundary;
  std::set<EdgeKey> ring;
  const std::size_t n = channel.ring.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    const Point a = channel.ring[i], b = channel.ring[(i + 1) % n];
    bank[{a.x, a.y}] |= i < channel.farEnd ? 1 : 2;
    boundary.push_back({a, b, 0});
    ring.insert(std::minmax(Key{a.x, a.y}, Key{b.x, b.y}));
  }
  const AreaIndex water(boundary);
  for (const Triangle &t : mesh.triangles)
  {
    const int id[3] = {t.a, t.b, t.c};
    if (!water.holdsCentroid(mesh.vertices[t.a], mesh.vertices[t.b], mesh.vertices[t.c]))
      continue;
    for (int k = 0; k < 3; ++k)
    {
      const int u = id[k], v = id[(k + 1) % 3];
      const Key a{mesh.vertices[u].x, mesh.vertices[u].y}, b{mesh.vertices[v].x, mesh.vertices[v].y};
      const auto on = bank.find(a), to = bank.find(b);
      if (on == bank.end() || to == bank.end() || (on->second & to->second))
        continue;
      const EdgeKey e = std::minmax(a, b);
      if (!ring.count(e) && seen.insert(e).second)
        out.push_back({u, v, channel.level, channel.outer < 0});
    }
  }
}

void writeSurface(std::FILE *out, const char *name, const TinField &tin, const std::vector<bool> &landMask,
                  const SparseChart &chart, const std::vector<IsobathPair> &channels)
{
  const Triangulation &mesh = tin.ct.mesh;
  std::vector<WallEdge> edges;
  std::set<EdgeKey> seen;
  for (const bool outermost : {true, false})
    for (const IsobathPair &c : channels)
      if (c.channel >= 0 && (c.outer < 0) == outermost)
        addWallEdges(mesh, c, seen, edges);
  std::size_t outer = 0;
  for (const WallEdge &e : edges)
    outer += e.outer;
  std::fprintf(out, "SURFACE %s %zu %zu %zu\n", name, mesh.vertices.size(), mesh.triangles.size(), edges.size());
  for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    std::fprintf(out, "%.3f %.3f %.4f\n", mesh.vertices[i].x / chart.scaleX, mesh.vertices[i].y / chart.scaleY,
                 tin.depth[i]);
  const LandQuery land(chart.land);
  std::size_t shut = 0; // water faces that the product mask closes because they touch the shore
  for (std::size_t i = 0; i < mesh.triangles.size(); ++i)
  {
    const Triangle &t = mesh.triangles[i];
    const Point a = mesh.vertices[t.a], b = mesh.vertices[t.b], c = mesh.vertices[t.c];
    const bool dry = land.contains((a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0);
    shut += !dry && i < landMask.size() && landMask[i];
    std::fprintf(out, "%d %d %d %d\n", t.a, t.b, t.c, dry ? 1 : 0);
  }
  for (const WallEdge &e : edges)
    std::fprintf(out, "%d %d %g %d\n", e.u, e.v, e.level, e.outer ? 1 : 0);
  std::printf("%s wall_to_wall %zu all_levels %zu vertices %zu faces %zu water_shut_by_mask %zu\n", name, outer,
              edges.size(), mesh.vertices.size(), mesh.triangles.size(), shut);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc != 3)
    return std::fprintf(stderr, "usage: %s CHART OUT.txt\n", argv[0]), 2;
  const SparseChart chart = readChart(argv[1]);
  IsobathPairParams pairs;
  pairs.channelsOnly = true;
  const std::vector<IsobathPair> channels = findIsobathPairs(chart, pairs);
  std::FILE *out = std::fopen(argv[2], "w");
  if (!out)
    return std::perror(argv[2]), 1;
  SurfaceParams params;
  const SurfaceBuild naive = buildSurface(chart, surface::SurfaceMethod::Naive, params);
  writeSurface(out, "naive", naive.tin, naive.landMask, chart, channels);
  params.tension.channelBeds = false;
  const SurfaceBuild off = buildSurface(chart, surface::SurfaceMethod::Tension, params);
  writeSurface(out, "off", off.tin, off.landMask, chart, channels);
  params.tension.channelBeds = true;
  const SurfaceBuild on = buildSurface(chart, surface::SurfaceMethod::Tension, params);
  writeSurface(out, "on", on.tin, on.landMask, chart, channels);
  writeSurface(out, "drawn", drawTin(on.tin, {.undrawn = &on.landMask}).tin, {}, chart, channels);
  for (const ChannelBed &bed : findChannelBeds(chart, naive.tin, channels))
  {
    std::fprintf(out, "BED %zu\n", bed.line.size());
    for (std::size_t i = 0; i < bed.line.size(); ++i)
      std::fprintf(out, "%.3f %.3f %.4f\n", bed.line[i].x / chart.scaleX, bed.line[i].y / chart.scaleY, bed.depth[i]);
  }
  return std::fclose(out) == 0 ? 0 : 1;
}
