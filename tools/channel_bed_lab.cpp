// #258 channel_bed_lab: the product surface without and with channel beds.
//
// Without --hide: edges that join the two walls of a channel, and triangles whose three corners lie on walls.
// With --hide K: every K-th sounding inside a channel is taken off the chart (fold F of K), both surfaces are built
// from what is left, channels included, and every hidden sounding is compared with them.
//
// usage: channel_bed_lab --chart C [--hide K --fold F]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "interpolate/sample.h"

using namespace leadline;

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;

std::vector<IsobathPair> channelsOf(const SparseChart &chart)
{
  IsobathPairParams params;
  params.channelsOnly = true;
  std::vector<IsobathPair> pairs = findIsobathPairs(chart, params);
  std::erase_if(pairs, [](const IsobathPair &p) { return p.channel < 0 || p.outer >= 0; });
  return pairs;
}

SurfaceBuild surfaceOf(const SparseChart &chart, bool beds)
{
  SurfaceParams params;
  params.tension.channelBeds = beds;
  return buildSurface(chart, surface::kDefaultSurfaceMethod, params);
}

struct Shots
{
  std::size_t edges = 0;
  std::size_t flat = 0;
  std::size_t faces = 0;
};

Shots shotsIn(const Triangulation &mesh, const IsobathPair &channel)
{
  std::map<Key, int> bank;
  std::vector<AreaIndex::Edge> boundary;
  std::set<std::pair<Key, Key>> ring;
  const std::size_t n = channel.ring.size();
  for (std::size_t i = 0; i < n; ++i)
  {
    const Point a = channel.ring[i], b = channel.ring[(i + 1) % n];
    bank[{a.x, a.y}] |= i < channel.farEnd ? 1 : 2;
    boundary.push_back({a, b, 0});
    ring.insert({{a.x, a.y}, {b.x, b.y}}), ring.insert({{b.x, b.y}, {a.x, a.y}});
  }
  const AreaIndex water(boundary);
  std::set<std::pair<Key, Key>> shots;
  Shots out;
  for (const Triangle &t : mesh.triangles)
  {
    const Point p[3] = {mesh.vertices[t.a], mesh.vertices[t.b], mesh.vertices[t.c]};
    if (!water.holdsCentroid(p[0], p[1], p[2]))
      continue;
    int on[3];
    for (int k = 0; k < 3; ++k)
    {
      const auto it = bank.find({p[k].x, p[k].y});
      on[k] = it == bank.end() ? 0 : it->second;
    }
    ++out.faces;
    out.flat += on[0] && on[1] && on[2];
    for (int k = 0; k < 3; ++k)
    {
      const int m = (k + 1) % 3;
      const Key a{p[k].x, p[k].y}, b{p[m].x, p[m].y};
      if (on[k] && on[m] && !(on[k] & on[m]) && !ring.count({a, b}))
        shots.insert(std::minmax(a, b));
    }
  }
  out.edges = shots.size();
  return out;
}

void countShots(const SparseChart &chart)
{
  const std::vector<IsobathPair> channels = channelsOf(chart);
  for (const bool beds : {false, true})
  {
    const SurfaceBuild s = surfaceOf(chart, beds);
    Shots all;
    for (const IsobathPair &c : channels)
    {
      const Shots one = shotsIn(s.tin.ct.mesh, c);
      all.edges += one.edges, all.flat += one.flat, all.faces += one.faces;
    }
    std::printf("SHOTS beds %d channels %zu wall_to_wall %zu flat %zu faces %zu\n", beds, channels.size(), all.edges,
                all.flat, all.faces);
  }
}

void hideSoundings(SparseChart chart, std::size_t every, std::size_t fold)
{
  struct Hidden
  {
    Sounding sounding;
    double level;
    int channel;
  };
  const std::vector<IsobathPair> channels = channelsOf(chart);
  std::vector<Hidden> hidden;
  std::vector<char> gone(chart.soundings.size(), 0);
  std::size_t seen = 0;
  for (std::size_t c = 0; c < channels.size(); ++c)
  {
    const RingRegion water(channels[c].ring);
    std::vector<std::size_t> in;
    for (std::size_t i = 0; i < chart.soundings.size(); ++i)
      if (!gone[i] && chart.soundings[i].role == SoundingRole::Cartographic &&
          chart.soundings[i].depth > channels[c].level && water.side(chart.soundings[i].pos) == RingSide::Inside)
        in.push_back(i);
    std::sort(in.begin(), in.end(),
              [&](std::size_t a, std::size_t b)
              {
                const Point p = chart.soundings[a].pos, q = chart.soundings[b].pos;
                return std::make_pair(p.x, p.y) < std::make_pair(q.x, q.y);
              });
    for (const std::size_t i : in)
      if (in.size() > 1 && seen++ % every == fold)
        gone[i] = 1, hidden.push_back({chart.soundings[i], channels[c].level, static_cast<int>(c)});
  }
  std::vector<Sounding> kept;
  for (std::size_t i = 0; i < chart.soundings.size(); ++i)
    if (!gone[i])
      kept.push_back(chart.soundings[i]);
  chart.soundings = kept;
  const SurfaceBuild off = surfaceOf(chart, false), on = surfaceOf(chart, true);
  const Dcel a = buildDcel(off.tin.ct), b = buildDcel(on.tin.ct);
  for (const Hidden &h : hidden)
  {
    const auto z = sampleDepth(off.tin, a, h.sounding.pos), w = sampleDepth(on.tin, b, h.sounding.pos);
    if (z && w)
      std::printf("HIDDEN %d %.3f %.3f %.3f %.3f\n", h.channel, h.level, h.sounding.depth, *z, *w);
  }
}

} // namespace

int main(int argc, char **argv)
{
  const char *path = nullptr;
  std::size_t every = 0, fold = 0;
  for (int i = 1; i + 1 < argc; i += 2)
  {
    if (!std::strcmp(argv[i], "--chart"))
      path = argv[i + 1];
    else if (!std::strcmp(argv[i], "--hide"))
      every = static_cast<std::size_t>(std::atoi(argv[i + 1]));
    else if (!std::strcmp(argv[i], "--fold"))
      fold = static_cast<std::size_t>(std::atoi(argv[i + 1]));
  }
  if (!path)
    return std::fprintf(stderr, "usage: %s --chart C [--hide K --fold F]\n", argv[0]), 2;
  const SparseChart chart = readChart(path);
  every ? hideSoundings(chart, every, fold) : countShots(chart);
  return 0;
}
