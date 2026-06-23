#include "contour_generalize.h"

#include <array>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;
Key key(const Point &p) { return {p.x, p.y}; }

// Граф сшивки: точки + смежность (сосед, индекс ребра) + флаги использованных рёбер.
struct StitchGraph
{
  std::vector<Point> pts;
  std::vector<std::vector<std::pair<int, std::size_t>>> adj;
  std::vector<bool> used;

  bool hasFree(int v) const
  {
    for (const auto &[nb, e] : adj[static_cast<std::size_t>(v)])
    {
      (void)nb;
      if (!used[e])
      {
        return true;
      }
    }
    return false;
  }

  // Пройти цепочку от start по неиспользованным рёбрам до тупика; помечает пройденные рёбра.
  std::vector<Point> walk(int start)
  {
    std::vector<Point> chain{pts[static_cast<std::size_t>(start)]};
    int cur = start;
    bool advanced = true;
    while (advanced)
    {
      advanced = false;
      for (const auto &[nb, e] : adj[static_cast<std::size_t>(cur)])
      {
        if (!used[e])
        {
          used[e] = true;
          chain.push_back(pts[static_cast<std::size_t>(nb)]);
          cur = nb;
          advanced = true;
          break;
        }
      }
    }
    return chain;
  }
};

// Двусторонняя смежность из рёбер (каждое ребро — обе вершины) + сброс флагов used.
void buildAdjacency(StitchGraph &g, const std::vector<std::array<int, 2>> &edge)
{
  g.adj.resize(g.pts.size());
  for (std::size_t e = 0; e < edge.size(); ++e)
  {
    g.adj[static_cast<std::size_t>(edge[e][0])].push_back({edge[e][1], e});
    g.adj[static_cast<std::size_t>(edge[e][1])].push_back({edge[e][0], e});
  }
  g.used.assign(edge.size(), false);
}

// Построить граф сшивки: интернировать точки в индексы, собрать рёбра, затем смежность.
StitchGraph buildStitchGraph(const std::vector<Segment> &segs)
{
  std::map<Key, int> id;
  StitchGraph g;
  auto intern = [&](const Point &p)
  {
    auto it = id.find(key(p));
    if (it != id.end())
    {
      return it->second;
    }
    const int n = static_cast<int>(g.pts.size());
    id.emplace(key(p), n);
    g.pts.push_back(p);
    return n;
  };
  std::vector<std::array<int, 2>> edge;
  edge.reserve(segs.size());
  for (const Segment &s : segs)
  {
    edge.push_back({intern(s.a), intern(s.b)});
  }
  buildAdjacency(g, edge);
  return g;
}

// Сшить неупорядоченные отрезки в полилинии. Концы соседних кроссингов marching-squares точно
// совпадают (одна квантизация той же точки), поэтому склейка по точному равенству корректна.
// Замкнутое кольцо приходит цепочкой с front()==back(); открытая дуга — концы степени 1.
std::vector<std::vector<Point>> stitch(const std::vector<Segment> &segs)
{
  StitchGraph g = buildStitchGraph(segs);
  std::vector<std::vector<Point>> chains;
  for (std::size_t v = 0; v < g.pts.size(); ++v) // открытые дуги — от концов (нечётная степень)
  {
    if (g.adj[v].size() % 2 == 1)
    {
      while (g.hasFree(static_cast<int>(v)))
      {
        chains.push_back(g.walk(static_cast<int>(v)));
      }
    }
  }
  for (std::size_t v = 0; v < g.pts.size(); ++v) // остаток — замкнутые кольца
  {
    while (g.hasFree(static_cast<int>(v)))
    {
      chains.push_back(g.walk(static_cast<int>(v)));
    }
  }
  return chains;
}

// Перпендикуляр от p до прямой a-b больше eps? Точно: cross^2 > eps^2*len^2 (a==b -> |ap|>eps).
bool farther(const Point &a, const Point &b, const Point &p, std::int64_t eps)
{
  const __int128 dx = b.x - a.x;
  const __int128 dy = b.y - a.y;
  const __int128 ex = p.x - a.x;
  const __int128 ey = p.y - a.y;
  const __int128 e2 = static_cast<__int128>(eps) * eps;
  const __int128 len2 = dx * dx + dy * dy;
  if (len2 == 0)
  {
    return ex * ex + ey * ey > e2;
  }
  const __int128 cross = dx * ey - dy * ex;
  return cross * cross > e2 * len2;
}

// |cross(a->b, a->p)|^2 — мера удалённости p от прямой a-b при общем знаменателе len2.
__int128 crossSq(const Point &a, const Point &b, const Point &p)
{
  const __int128 cross =
      (static_cast<__int128>(b.x - a.x) * (p.y - a.y)) - (static_cast<__int128>(b.y - a.y) * (p.x - a.x));
  return cross * cross;
}

// Douglas-Peucker по индексам [lo,hi]: в keep уходят сохранённые внутренние индексы (по возрастанию).
void douglasPeucker(const std::vector<Point> &pl, int lo, int hi, std::int64_t eps, std::vector<int> &keep)
{
  if (hi <= lo + 1)
  {
    return;
  }
  __int128 best = -1;
  int bi = -1;
  for (int k = lo + 1; k < hi; ++k)
  {
    const __int128 d =
        crossSq(pl[static_cast<std::size_t>(lo)], pl[static_cast<std::size_t>(hi)], pl[static_cast<std::size_t>(k)]);
    if (d > best)
    {
      best = d;
      bi = k;
    }
  }
  if (bi >= 0 && farther(pl[static_cast<std::size_t>(lo)], pl[static_cast<std::size_t>(hi)],
                         pl[static_cast<std::size_t>(bi)], eps))
  {
    douglasPeucker(pl, lo, bi, eps, keep);
    keep.push_back(bi);
    douglasPeucker(pl, bi, hi, eps, keep);
  }
}

// Расстояние² от p до отрезка a-b ≤ m²? Точно в __int128 (clamp к концам отрезка).
bool withinMargin(const Point &p, const Point &a, const Point &b, std::int64_t m)
{
  const __int128 abx = b.x - a.x;
  const __int128 aby = b.y - a.y;
  const __int128 apx = p.x - a.x;
  const __int128 apy = p.y - a.y;
  const __int128 m2 = static_cast<__int128>(m) * m;
  const __int128 dot = apx * abx + apy * aby;
  if (dot <= 0)
  {
    return apx * apx + apy * apy <= m2;
  }
  const __int128 len2 = abx * abx + aby * aby;
  if (dot >= len2)
  {
    const __int128 bpx = p.x - b.x;
    const __int128 bpy = p.y - b.y;
    return bpx * bpx + bpy * bpy <= m2;
  }
  // перпендикуляр² = |ap|² - dot²/len2 ; сравниваем ×len2, чтобы остаться в целых
  return (apx * apx + apy * apy) * len2 - dot * dot <= m2 * len2;
}

// Вершина у break-line — её НЕ упрощаем (якорь DP), иначе контур вдоль констрейнта даёт сливер.
bool nearBreakLine(const Point &p, const std::vector<Segment> &lines, std::int64_t margin)
{
  if (margin <= 0)
  {
    return false;
  }
  for (const Segment &s : lines)
  {
    if (withinMargin(p, s.a, s.b, margin))
    {
      return true;
    }
  }
  return false;
}

// Индексы сохранённых вершин цепочки: концы + вершины у break-lines — якоря, между ними Douglas-Peucker.
std::vector<int> keepIndices(const std::vector<Point> &chain, std::int64_t eps, const std::vector<Segment> &lines,
                             std::int64_t margin)
{
  const int last = static_cast<int>(chain.size()) - 1;
  std::vector<int> anchors{0}; // концы + защищённые вершины разбивают цепочку на DP-участки
  for (int k = 1; k < last; ++k)
  {
    if (nearBreakLine(chain[static_cast<std::size_t>(k)], lines, margin))
    {
      anchors.push_back(k);
    }
  }
  anchors.push_back(last);
  std::vector<int> keep{anchors.front()};
  for (std::size_t i = 0; i + 1 < anchors.size(); ++i)
  {
    douglasPeucker(chain, anchors[i], anchors[i + 1], eps, keep);
    keep.push_back(anchors[i + 1]);
  }
  return keep;
}

void appendSimplified(const std::vector<Point> &chain, std::int64_t eps, const std::vector<Segment> &lines,
                      std::int64_t margin, std::vector<Segment> &out)
{
  if (chain.size() < 2)
  {
    return;
  }
  const std::vector<int> keep = keepIndices(chain, eps, lines, margin);
  for (std::size_t k = 0; k + 1 < keep.size(); ++k)
  {
    const Point &a = chain[static_cast<std::size_t>(keep[k])];
    const Point &b = chain[static_cast<std::size_t>(keep[k + 1])];
    if (a != b)
    {
      out.push_back(Segment{a, b});
    }
  }
}

} // namespace

Contour generalizeContour(const Contour &contour, std::int64_t epsilonGrid, const std::vector<Segment> &breakLines,
                          std::int64_t protectMargin)
{
  if (epsilonGrid <= 0)
  {
    return contour;
  }
  Contour out;
  out.level = contour.level;
  for (const std::vector<Point> &chain : stitch(contour.segments))
  {
    appendSimplified(chain, epsilonGrid, breakLines, protectMargin, out.segments);
  }
  return out;
}

} // namespace leadline
