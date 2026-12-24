// #258 channel_midline_lab: edges that join the two walls of a #255 channel, on the chart's own TIN and after the
// middle line has been put into the triangulation as constrained edges. Plan geometry only; no depth is assigned.
//
// The middle line is the chordal axis of the channel polygon (Prasad 1997): midpoints of the edges that join the walls
// in the constrained Delaunay triangulation of the polygon alone, in their order along the channel.
//
// usage: channel_midline_lab --chart C --pairs P --out O
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>

#include "chart_reader.h"
#include "predicates.h"
#include "stage4.h"

using namespace leadline;
namespace
{
struct Less
{
  bool operator()(const Point &a, const Point &b) const { return a.x != b.x ? a.x < b.x : a.y < b.y; }
};
using Edge = std::pair<int, int>;
struct Channel
{
  int id = 0, outer = -1, far = 0, channel = -1, side = 0;
  double lengthM = 0;
  std::vector<Point> ring;
  std::map<Point, int, Less> bank; // 1, 2, or 3 where both banks meet
  Point lo, hi;
};
std::vector<Channel> readPairs(const char *path)
{
  std::ifstream in(path);
  std::map<int, Channel> all;
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream s(line);
    std::string k;
    int id = 0;
    s >> k >> id;
    if (k == "PAIR")
    {
      Channel &c = all[id];
      c.id = id;
      std::vector<double> f(16);
      f[0] = id;
      for (int i = 1; i < 16; ++i)
        s >> f[static_cast<std::size_t>(i)];
      c.side = static_cast<int>(f[2]), c.lengthM = f[3], c.outer = static_cast<int>(f[11]);
      c.far = static_cast<int>(f[12]), c.channel = static_cast<int>(f[15]);
    }
    else if (k == "RINGPT")
    {
      Point p;
      s >> p.x >> p.y;
      all[id].ring.push_back(p);
    }
  }
  std::vector<Channel> out;
  for (auto &[id, c] : all)
  {
    if (c.channel < 0 || c.outer >= 0 || c.ring.size() < 4)
      continue;
    c.lo = c.hi = c.ring[0];
    for (std::size_t i = 0; i < c.ring.size(); ++i)
    {
      const Point p = c.ring[i];
      c.bank[p] |= static_cast<int>(i) < c.far ? 1 : 2;
      c.lo = {std::min(c.lo.x, p.x), std::min(c.lo.y, p.y)}, c.hi = {std::max(c.hi.x, p.x), std::max(c.hi.y, p.y)};
    }
    out.push_back(std::move(c));
  }
  return out;
}
// Three times the centroid against the ring: exact crossing parity.
bool inside(const Channel &c, const Point &q3)
{
  bool in = false;
  for (std::size_t i = 0, j = c.ring.size() - 1; i < c.ring.size(); j = i++)
  {
    const Point a{c.ring[j].x * 3, c.ring[j].y * 3}, b{c.ring[i].x * 3, c.ring[i].y * 3};
    if ((a.y > q3.y) != (b.y > q3.y) && (orient2d(a, b, q3) > 0) == (b.y > a.y))
      in = !in;
  }
  return in;
}
struct Count
{
  int wallToWall = 0, allWall = 0, sameWall = 0, faces = 0;
};
Edge key(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

template <class F> void facesInside(const Triangulation &m, const Channel &c, const std::vector<int> &order, F f)
{
  // order: faces sorted by smallest x
  for (const int k : order)
  {
    const Triangle &t = m.triangles[static_cast<std::size_t>(k)];
    const Point a = m.vertices[t.a], b = m.vertices[t.b], d = m.vertices[t.c];
    if (std::min({a.x, b.x, d.x}) > c.hi.x)
      break;
    if (std::max({a.x, b.x, d.x}) < c.lo.x || std::min({a.y, b.y, d.y}) > c.hi.y || std::max({a.y, b.y, d.y}) < c.lo.y)
      continue;
    if (inside(c, {a.x + b.x + d.x, a.y + b.y + d.y}))
      f(t);
  }
}
std::vector<int> byX(const Triangulation &m)
{
  std::vector<int> o(m.triangles.size());
  std::vector<std::int64_t> x(o.size());
  for (std::size_t i = 0; i < o.size(); ++i)
  {
    const Triangle &t = m.triangles[i];
    o[i] = static_cast<int>(i), x[i] = std::min({m.vertices[t.a].x, m.vertices[t.b].x, m.vertices[t.c].x});
  }
  std::sort(o.begin(), o.end(), [&](int a, int b) { return x[a] < x[b]; });
  return o;
}
Count count(const Triangulation &m, const Channel &c, const std::vector<int> &order, std::ostream *dump,
            const char *tag)
{
  std::set<Edge> ringEdges;
  std::map<Point, int, Less> at;
  Count r;
  std::set<Edge> seen, walls;
  std::set<std::pair<Point, Point>, bool (*)(const std::pair<Point, Point> &, const std::pair<Point, Point> &)> ring(
      [](const auto &a, const auto &b)
      { return Less{}(a.first, b.first) || (!Less{}(b.first, a.first) && Less{}(a.second, b.second)); });
  for (std::size_t i = 0, j = c.ring.size() - 1; i < c.ring.size(); j = i++)
  {
    ring.insert({c.ring[j], c.ring[i]});
    ring.insert({c.ring[i], c.ring[j]});
  }
  facesInside(m, c, order,
              [&](const Triangle &t)
              {
                ++r.faces;
                const int v[3] = {t.a, t.b, t.c};
                int w[3];
                for (int i = 0; i < 3; ++i)
                {
                  const auto it = c.bank.find(m.vertices[v[i]]);
                  w[i] = it == c.bank.end() ? 0 : it->second;
                }
                const bool all = w[0] && w[1] && w[2];
                r.allWall += all;
                r.sameWall += all && (w[0] & w[1] & w[2]);
                for (int i = 0; i < 3; ++i)
                {
                  const int j = (i + 1) % 3;
                  if (w[i] && w[j] && !(w[i] & w[j]) && !ring.count({m.vertices[v[i]], m.vertices[v[j]]}))
                    walls.insert(key(v[i], v[j]));
                }
                if (dump)
                  *dump << tag << ' ' << c.id << ' ' << m.vertices[t.a].x << ' ' << m.vertices[t.a].y << ' '
                        << m.vertices[t.b].x << ' ' << m.vertices[t.b].y << ' ' << m.vertices[t.c].x << ' '
                        << m.vertices[t.c].y << ' ' << w[0] << w[1] << w[2] << "\n";
              });
  r.wallToWall = static_cast<int>(walls.size());
  return r;
}
// Midpoints of the wall-to-wall edges of the polygon's own triangulation, from the near end to the far end.
std::vector<Point> middle(const Channel &c)
{
  std::vector<Point> pts;
  std::map<Point, int, Less> id;
  std::vector<int> idx;
  for (const Point &p : c.ring)
  {
    const auto [it, fresh] = id.insert({p, static_cast<int>(pts.size())});
    if (fresh)
      pts.push_back(p);
    idx.push_back(it->second);
  }
  std::vector<ConstraintSegment> cs;
  for (std::size_t i = 0, j = idx.size() - 1; i < idx.size(); j = i++)
    if (idx[i] != idx[j])
      cs.push_back({idx[j], idx[i], false});
  const ConstrainedTriangulation ct = delaunayConstrained(pts, cs);
  std::map<Point, int, Less> pos;
  for (std::size_t i = 0; i < c.ring.size(); ++i)
    pos.insert({c.ring[i], static_cast<int>(i)});
  std::set<Edge> cross; // (near bank index, far bank index)
  const int n = static_cast<int>(c.ring.size());
  facesInside(ct.mesh, c, byX(ct.mesh),
              [&](const Triangle &t)
              {
                const int v[3] = {t.a, t.b, t.c};
                for (int i = 0; i < 3; ++i)
                {
                  int a = pos.at(ct.mesh.vertices[v[i]]), b = pos.at(ct.mesh.vertices[v[(i + 1) % 3]]);
                  if (a > b)
                    std::swap(a, b);
                  if (a < c.far && b >= c.far && b - a != 1 && b - a != n - 1)
                    cross.insert({a, b});
                }
              });
  std::vector<Edge> order(cross.begin(), cross.end());
  std::sort(order.begin(), order.end(), [](const Edge &p, const Edge &q)
            { return p.first - p.second != q.first - q.second ? p.first - p.second < q.first - q.second : p < q; });
  std::vector<Point> all;
  std::vector<double> width;
  for (const auto &[a, b] : order)
  {
    const Point p = c.ring[static_cast<std::size_t>(a)], q = c.ring[static_cast<std::size_t>(b)];
    const Point m{(p.x + q.x) / 2, (p.y + q.y) / 2};
    if (all.empty() || all.back() != m)
    {
      all.push_back(m);
      width.push_back(dist(p, q));
    }
  }
  // One node per half width where the walls allow it: the farthest midpoint that is seen from the last one.
  const auto seen = [&](const Point &p, const Point &q)
  {
    for (std::size_t i = 0, j = c.ring.size() - 1; i < c.ring.size(); j = i++)
      if (segProperlyCross(p, q, c.ring[j], c.ring[i]))
        return false;
    return true;
  };
  std::vector<Point> line;
  for (std::size_t i = 0; i < all.size();)
  {
    line.push_back(all[i]);
    std::size_t next = i + 1;
    for (std::size_t j = i + 2; j < all.size() && dist(all[i], all[j]) <= 0.5 * width[i]; ++j)
      if (seen(all[i], all[j]))
        next = j;
    i = next;
  }
  return line;
}
} // namespace

int main(int argc, char **argv)
{
  if (argc != 7)
    return 2;
  const SparseChart chart = readChart(argv[2]);
  const std::vector<Channel> channels = readPairs(argv[4]);
  std::ofstream out(argv[6]);
  const ConstrainedTriangulation before = buildMeshFromChart(chart).tin.ct;
  struct
  {
    std::vector<Point> nodes;
    std::vector<ConstraintSegment> constraints;
  } in{before.mesh.vertices, before.constrained};
  const std::vector<int> o0 = byX(before.mesh);
  std::map<Point, int, Less> node;
  for (std::size_t i = 0; i < in.nodes.size(); ++i)
    node.insert({in.nodes[i], static_cast<int>(i)});
  int skipped = 0, links = 0;
  const std::vector<ConstraintSegment> charted = in.constraints;
  int crossed = 0; // links left out because the line of another channel is already there
  std::vector<std::vector<Point>> lines;
  for (const Channel &c : channels)
  {
    lines.push_back(middle(c));
    std::vector<std::pair<Point, Point>> near;
    for (const ConstraintSegment &s : charted)
    {
      const Point a = in.nodes[s.u], b = in.nodes[s.v];
      if (std::max(a.x, b.x) >= c.lo.x && std::min(a.x, b.x) <= c.hi.x && std::max(a.y, b.y) >= c.lo.y &&
          std::min(a.y, b.y) <= c.hi.y)
        near.push_back({a, b});
    }
    const std::size_t chartedNear = near.size();
    for (std::size_t i = charted.size(); i < in.constraints.size(); ++i)
      near.push_back({in.nodes[in.constraints[i].u], in.nodes[in.constraints[i].v]});
    const auto obstacle = [&](const Point &a, const Point &p)
    {
      return std::find_if(near.begin(), near.end(),
                          [&](const auto &s) { return segProperlyCross(a, p, s.first, s.second); });
    };
    const auto link = [&](int u, int v)
    {
      if (u != v)
      {
        in.constraints.push_back({u, v, false});
        near.push_back({in.nodes[static_cast<std::size_t>(u)], in.nodes[static_cast<std::size_t>(v)]});
      }
    };
    int last = -1;
    for (const Point &p : lines.back())
    {
      const auto [it, fresh] = node.insert({p, static_cast<int>(in.nodes.size())});
      if (fresh)
        in.nodes.push_back(p);
      if (last >= 0 && last != it->second)
      {
        const Point a = in.nodes[static_cast<std::size_t>(last)];
        ++links;
        const auto hit = obstacle(a, p);
        if (hit == near.end())
          link(last, it->second);
        else
        {
          // Go through a vertex of the isobath in the way; the isobath itself is not touched.
          const bool ownLine = hit - near.begin() >= static_cast<std::ptrdiff_t>(chartedNear);
          bool joined = false;
          const std::array<Point, 2> ends{hit->first, hit->second};
          for (const Point &v : ends)
            if (!joined && obstacle(a, v) == near.end() && obstacle(v, p) == near.end())
            {
              link(last, node.at(v)), link(node.at(v), it->second);
              joined = true;
            }
          if (!joined)
            ++(ownLine ? crossed : skipped);
        }
      }
      last = it->second;
    }
  }
  Count b, a;
  int bad = 0;
  const ConstrainedTriangulation after = delaunayConstrained(in.nodes, in.constraints);
  const std::vector<int> o1 = byX(after.mesh);
  for (std::size_t i = 0; i < channels.size(); ++i)
  {
    const Channel &c = channels[i];
    const Count x = count(before.mesh, c, o0, &out, "B"), y = count(after.mesh, c, o1, &out, "A");
    out << "CHANNEL " << c.id << ' ' << c.lengthM << ' ' << x.wallToWall << ' ' << x.allWall << ' ' << x.faces << ' '
        << y.wallToWall << ' ' << y.allWall << ' ' << y.faces << "\n";
    for (const Point &p : lines[i])
      out << "LINE " << c.id << ' ' << p.x << ' ' << p.y << "\n";
    b.wallToWall += x.wallToWall, b.allWall += x.allWall, b.faces += x.faces;
    a.wallToWall += y.wallToWall, a.allWall += y.allWall, a.faces += y.faces, a.sameWall += y.sameWall;
    bad += x.wallToWall > 0;
  }
  std::printf("channels %zu with_shots %d | before wall-wall %d all-wall %d faces %d | after %d %d (one wall %d) %d | "
              "links %d at isobath %d at other line %d\n",
              channels.size(), bad, b.wallToWall, b.allWall, b.faces, a.wallToWall, a.allWall, a.sameWall, a.faces,
              links, skipped, crossed);
  return 0;
}
