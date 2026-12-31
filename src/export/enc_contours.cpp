#include "export/enc_contours.h"

#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>

#include "geomorph/segment_index.h"

namespace leadline
{
namespace
{
using Ends = std::pair<Point, Point>;
using Key = std::pair<std::int64_t, std::int64_t>;
using Junctions = std::map<Key, std::vector<std::size_t>>;

Key key(Point p) { return {p.x, p.y}; }

Point project(const SparseChart &chart, double x, double y)
{
  const double wx = chart.originX + x / chart.scaleX;
  const double wy = chart.originY + y / chart.scaleY;
  const LonLat p = worldToLonLat(chart.georef, wx, wy);
  if (!(std::abs(p.lon) <= 180.0 && std::abs(p.lat) <= 90.0))
    throw std::invalid_argument("ENC export: GEOREF maps a contour vertex outside WGS84 bounds");
  return {std::llround(p.lon * kEncFactor), std::llround(p.lat * kEncFactor)};
}

bool validConfidence(const IsoSeg &s)
{
  return s.hasConfidence && s.minConfidence >= 0 && s.meanConfidence >= s.minConfidence && s.meanConfidence <= 1;
}

struct LevelEdges
{
  std::vector<std::size_t> source;
  std::vector<Ends> ends;
  Junctions junctions;
  std::vector<bool> used;
};

LevelEdges prepare(const SparseChart &chart, const IsoLevel &level, std::size_t &collapsed)
{
  LevelEdges edges;
  for (std::size_t i = 0; i < level.segs.size(); ++i)
  {
    const IsoSeg &s = level.segs[i];
    if (!validConfidence(s))
      throw std::invalid_argument("ENC export: missing or invalid contour confidence");
    const Point a = project(chart, s.ax, s.ay);
    const Point b = project(chart, s.bx, s.by);
    if (a == b)
    {
      ++collapsed;
      continue;
    }
    edges.junctions[key(a)].push_back(edges.ends.size());
    edges.junctions[key(b)].push_back(edges.ends.size());
    edges.source.push_back(i);
    edges.ends.emplace_back(a, b);
  }
  edges.used.resize(edges.ends.size());
  return edges;
}

EncContour walk(const IsoLevel &level, LevelEdges &edges, Point start, std::size_t next)
{
  EncContour line{level.level, {start}, {}};
  while (!edges.used[next])
  {
    edges.used[next] = true;
    const auto &[a, b] = edges.ends[next];
    const Point end = line.vertices.back() == a ? b : a;
    line.vertices.push_back(end);
    const IsoSeg &seg = level.segs[edges.source[next]];
    line.confidence.push_back({seg.meanConfidence, seg.minConfidence, seg.evidence});
    const auto &incident = edges.junctions.at(key(end));
    if (incident.size() != 2)
      break;
    next = incident[0] == next ? incident[1] : incident[0];
  }
  return line;
}

void appendLevel(const IsoLevel &level, LevelEdges &edges, std::vector<EncContour> &lines)
{
  for (const auto &[xy, incident] : edges.junctions)
  {
    if (incident.size() == 2)
      continue;
    for (const std::size_t i : incident)
      if (!edges.used[i])
        lines.push_back(walk(level, edges, {xy.first, xy.second}, i));
  }
  for (std::size_t i = 0; i < edges.ends.size(); ++i)
    if (!edges.used[i])
      lines.push_back(walk(level, edges, edges.ends[i].first, i));
}

void checkCrossings(const std::vector<Ends> &segments)
{
  SegmentIndex index;
  index.build(segments);
  for (const auto &[a, b] : segments)
    if (index.crossesInteger(a, b))
      throw std::invalid_argument("ENC export: contours cross on the WGS84 coordinate grid");
}
} // namespace

EncContours encContours(const SparseChart &chart, const std::vector<IsoLevel> &levels)
{
  if (!chart.georef.present)
    throw std::invalid_argument("ENC export: chart has no GEOREF; convert the source ENC with enc_to_chart.py");
  EncContours contours{{}, 0};
  std::vector<Ends> segments;
  for (const IsoLevel &level : levels)
  {
    LevelEdges edges = prepare(chart, level, contours.collapsed);
    segments.insert(segments.end(), edges.ends.begin(), edges.ends.end());
    appendLevel(level, edges, contours.lines);
  }
  if (segments.empty())
    throw std::invalid_argument("ENC export: no computed contour stretches on the WGS84 coordinate grid");
  checkCrossings(segments);
  return contours;
}
} // namespace leadline
