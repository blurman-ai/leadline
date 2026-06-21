#include "geomorph/contour_loop.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;
Key key(Point p) { return {p.x, p.y}; }

struct Adj
{
  std::map<Key, std::vector<Key>> nb;
  std::map<Key, Point> pos;
};

Adj buildAdj(const std::vector<Segment> &segs)
{
  Adj g;
  for (const Segment &s : segs)
  {
    g.nb[key(s.a)].push_back(key(s.b));
    g.nb[key(s.b)].push_back(key(s.a));
    g.pos[key(s.a)] = s.a;
    g.pos[key(s.b)] = s.b;
  }
  return g;
}

// Пройти от start по цепи степени-2; вернуть замкнутое кольцо (пусто, если цепь открытая/развилка).
std::vector<Point> walkLoop(const Adj &g, Key start, std::map<Key, bool> &visited)
{
  std::vector<Point> ring{g.pos.at(start)};
  visited[start] = true;
  Key prev = start;
  Key cur = g.nb.at(start)[0];
  while (cur != start)
  {
    const std::vector<Key> &nb = g.nb.at(cur);
    if (nb.size() != 2 || visited[cur])
    {
      return {}; // открытая цепочка / развилка
    }
    ring.push_back(g.pos.at(cur));
    visited[cur] = true;
    const Key next = (nb[0] == prev) ? nb[1] : nb[0];
    prev = cur;
    cur = next;
  }
  return ring;
}

void stitchLevel(double level, const std::vector<Segment> &segs, std::vector<ContourLoop> &out)
{
  const Adj g = buildAdj(segs);
  std::map<Key, bool> visited;
  for (const auto &kv : g.nb)
  {
    if (visited[kv.first] || kv.second.size() != 2)
    {
      continue;
    }
    std::vector<Point> ring = walkLoop(g, kv.first, visited);
    if (ring.size() >= 3)
    {
      out.push_back(ContourLoop{level, std::move(ring)});
    }
  }
}

} // namespace

std::vector<ContourLoop> stitchLoops(const SparseChart &chart)
{
  std::vector<ContourLoop> out;
  for (const Contour &c : chart.contours)
  {
    stitchLevel(c.level, c.segments, out);
  }
  return out;
}

bool pointInLoop(const std::vector<Point> &ring, Point p)
{
  bool in = false;
  const std::size_t m = ring.size();
  for (std::size_t i = 0, j = m - 1; i < m; j = i++)
  {
    const Point &a = ring[i];
    const Point &b = ring[j];
    if ((a.y > p.y) != (b.y > p.y))
    {
      const double xcross =
          static_cast<double>(b.x - a.x) * static_cast<double>(p.y - a.y) / static_cast<double>(b.y - a.y) +
          static_cast<double>(a.x);
      if (static_cast<double>(p.x) < xcross)
      {
        in = !in;
      }
    }
  }
  return in;
}

} // namespace leadline
