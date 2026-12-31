#include "interpolate/level_line_slope.h"

#include <cmath>
#include <cstddef>
#include <numeric>

namespace leadline
{

namespace
{

using Vec = std::array<double, 2>;

std::size_t at(int i) { return static_cast<std::size_t>(i); }

double dot(const Vec &a, const Vec &b) { return a[0] * b[0] + a[1] * b[1]; }

Vec along(const TinField &tin, int from, int to)
{
  const Point a = tin.ct.mesh.vertices[at(from)];
  const Point b = tin.ct.mesh.vertices[at(to)];
  return {static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y)};
}

Vec unit(const Vec &a)
{
  const double l = std::hypot(a[0], a[1]);
  return l > 0.0 ? Vec{a[0] / l, a[1] / l} : Vec{0.0, 0.0};
}

// What parts the bottom at a vertex.
struct LineVertex
{
  std::array<int, 2> sector{-1, -1}; // to the left of each way out along the line
  std::array<int, 2> next{-1, -1};
  int ways = 0;
  bool other = false; // a shore, a quay, a line of several depths or a third way
};

bool levelLine(const SectorSlopes &in, const HalfEdge &e, int to)
{
  const std::vector<double> &z = in.tin->depth;
  return e.constrained && !e.wall && e.twin >= 0 && z[at(e.origin)] == z[at(to)] && (*in.flat)[at(e.face)] == 0 &&
         (*in.flat)[at(in.dcel->halfEdges[at(e.twin)].face)] == 0;
}

std::vector<LineVertex> lineVertices(const SectorSlopes &in)
{
  std::vector<LineVertex> out(in.tin->depth.size());
  for (std::size_t h = 0; h < in.hard->size(); ++h)
  {
    if ((*in.hard)[h] == 0)
    {
      continue;
    }
    const HalfEdge &e = in.dcel->halfEdges[h];
    const int to = in.dcel->halfEdges[at(e.next)].origin;
    LineVertex &v = out[at(e.origin)];
    if (!levelLine(in, e, to))
    {
      v.other = out[at(to)].other = true; // the rim has no half-edge the other way
    }
    else if (v.ways == 2)
    {
      v.other = true;
    }
    else
    {
      v.sector[at(v.ways)] = (*in.sector)[h];
      v.next[at(v.ways++)] = to;
    }
  }
  return out;
}

// Square to the line at every vertex where one passes; zero elsewhere.
std::vector<Vec> normalsOf(const TinField &tin, const std::vector<LineVertex> &lines)
{
  std::vector<Vec> out(lines.size(), Vec{0.0, 0.0});
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    const LineVertex &v = lines[i];
    if (v.ways == 2 && !v.other && v.sector[0] != v.sector[1])
    {
      const Vec a = unit(along(tin, static_cast<int>(i), v.next[0]));
      const Vec b = unit(along(tin, static_cast<int>(i), v.next[1]));
      out[i] = unit({b[1] - a[1], a[0] - b[0]});
    }
  }
  return out;
}

// How far the next vertices of every sector lie off the line: the mean, weighted by itself.
std::vector<double> reachesOf(const SectorSlopes &in, const std::vector<Vec> &normal)
{
  std::vector<Vec> sum(in.sector->size(), Vec{0.0, 0.0});
  for (std::size_t c = 0; c < in.sector->size(); ++c)
  {
    const Triangle &t = in.tin->ct.mesh.triangles[c / 3];
    const std::array<int, 3> v = {t.a, t.b, t.c};
    const int here = v[c % 3];
    for (const std::size_t k : {(c + 1) % 3, (c + 2) % 3})
    {
      const double off = std::abs(dot(normal[at(here)], along(*in.tin, here, v[k])));
      Vec &s = sum[at((*in.sector)[c])];
      s = {s[0] + off * off, s[1] + off};
    }
  }
  std::vector<double> out(sum.size(), 0.0);
  for (std::size_t s = 0; s < sum.size(); ++s)
  {
    out[s] = sum[s][1] > 0.0 ? sum[s][0] / sum[s][1] : 0.0;
  }
  return out;
}

// Fritsch & Butland (1984) with the lengths of the two sides: at most three times the gentler slope.
double monotoneSlope(double a, double lengthA, double b, double lengthB)
{
  if (a * b <= 0.0)
  {
    return 0.0;
  }
  const double wa = lengthA + 2.0 * lengthB;
  const double wb = lengthB + 2.0 * lengthA;
  return (wa + wb) / (wa / a + wb / b);
}

} // namespace

std::vector<int> joinSlopesAcrossLevelLines(const SectorSlopes &in, std::vector<std::array<double, 2>> &slope)
{
  const std::vector<LineVertex> lines = lineVertices(in);
  const std::vector<Vec> normal = normalsOf(*in.tin, lines);
  const std::vector<double> reach = reachesOf(in, normal);
  std::vector<int> same(slope.size());
  std::iota(same.begin(), same.end(), 0);
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    const Vec n = normal[i];
    if (dot(n, n) > 0.0)
    {
      const auto [a, b] = lines[i].sector;
      const double m = monotoneSlope(dot(slope[at(a)], n), reach[at(a)], dot(slope[at(b)], n), reach[at(b)]);
      slope[at(a)] = slope[at(b)] = {m * n[0], m * n[1]};
      same[at(b)] = a;
    }
  }
  return same;
}

} // namespace leadline
