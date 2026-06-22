// ИГЛЫ (needle slivers, задача про гейт): вырожденные щепки от ВХОДНОГО артефакта чарта —
// пара почти совпадающих ОРИГИНАЛЬНЫХ вершин контура одного уровня глубины, соединённых
// constrained-ребром, образует треугольник с min-углом < 1°. Ruppert/fan-center их не чинит:
// короткое ребро НЕ снимешь (оно constrained и обе вершины — исходные узлы чарта).
//
// ОПРЕДЕЛЕНИЕ иглы (строго): грань-щепка (min-угол < kNeedleAngleDeg), у которой САМОЕ КОРОТКОЕ
// ребро — (a) constrained, (b) обе вершины provenance=CONTOUR (нашлись как вершины контура
// в исходном чарте), (c) равная глубина, (d) почти совпадают (длина <= kNearGrid grid-units).
//
// ИНСТРУМЕНТ (ungated): ядро геометрии (cdt/predicates/dcel) НЕ трогаем — только читаем CDT,
// классифицируем грани и пишем сайдкар + воркаут худшей иглы. Геометрия/углы считаются ЗДЕСЬ,
// в C++; Python только рисует по сайдкару.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kNeedleAngleDeg = 1.0; // игла: <1° (Ruppert/fan-center бессильны)
constexpr double kSliverAngleDeg = 10.0; // общая щепка (для контекста на оверлее)
constexpr std::int64_t kNearGrid = 4;    // «почти совпадают»: короткое ребро <= 4 grid-units

double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

double minAngle(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

std::int64_t len2(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

// Индексы вершин САМОГО КОРОТКОГО ребра грани.
std::pair<int, int> shortestEdgeIdx(const Triangle &t, const std::vector<Point> &v)
{
  const std::int64_t ab = len2(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
  const std::int64_t bc = len2(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
  const std::int64_t ca = len2(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
  if (ab <= bc && ab <= ca)
  {
    return {t.a, t.b};
  }
  return (bc <= ca) ? std::pair<int, int>{t.b, t.c} : std::pair<int, int>{t.c, t.a};
}

using CMap = std::map<std::pair<int, int>, bool>; // (min,max) -> wall?

CMap buildConstraintMap(const std::vector<ConstraintSegment> &cs)
{
  CMap m;
  for (const ConstraintSegment &c : cs)
  {
    m[{std::min(c.u, c.v), std::max(c.u, c.v)}] = c.wall;
  }
  return m;
}

bool isCon(const CMap &cmap, int u, int v) { return cmap.count({std::min(u, v), std::max(u, v)}) > 0; }
bool isWall(const CMap &cmap, int u, int v)
{
  auto it = cmap.find({std::min(u, v), std::max(u, v)});
  return it != cmap.end() && it->second;
}

// Множество координат, которые в исходном чарте были ВЕРШИНАМИ КОНТУРА (концы сегментов изобат).
std::set<std::pair<std::int64_t, std::int64_t>> contourVertexSet(const SparseChart &chart)
{
  std::set<std::pair<std::int64_t, std::int64_t>> s;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &seg : c.segments)
    {
      s.insert({seg.a.x, seg.a.y});
      s.insert({seg.b.x, seg.b.y});
    }
  }
  return s;
}

// Множество координат соундингов (для провенанса: SOUNDING имеет приоритет — несёт реальную глубину).
std::set<std::pair<std::int64_t, std::int64_t>> soundingSet(const SparseChart &chart)
{
  std::set<std::pair<std::int64_t, std::int64_t>> s;
  for (const Sounding &sd : chart.soundings)
  {
    s.insert({sd.pos.x, sd.pos.y});
  }
  return s;
}

struct NeedleRec // одна игла: индексы вершин, короткое ребро, min-угол, длина в grid-units
{
  std::size_t face = 0;
  int a = 0, b = 0, c = 0;     // вершины грани
  int su = 0, sv = 0;          // концы самого короткого (constrained) ребра
  double minAngleDeg = 0.0;
  std::int64_t shortLen2 = 0;  // квадрат длины короткого ребра, grid-units^2
  double depth = 0.0;          // равная глубина пары
};

} // namespace

int main(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "usage: needle_slivers <chart> <out.slv> <out.needles>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  const TinField tin = buildTinField(ct, in.depth);

  const CMap cmap = buildConstraintMap(ct.constrained);
  const std::set<std::pair<std::int64_t, std::int64_t>> ctrSet = contourVertexSet(chart);
  const std::set<std::pair<std::int64_t, std::int64_t>> sndSet = soundingSet(chart);

  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<double> &dep = in.depth;

  const auto isContour = [&](int i) {
    return ctrSet.count({v[static_cast<std::size_t>(i)].x, v[static_cast<std::size_t>(i)].y}) > 0;
  };
  const auto isSounding = [&](int i) {
    return sndSet.count({v[static_cast<std::size_t>(i)].x, v[static_cast<std::size_t>(i)].y}) > 0;
  };

  // Сайдкар .slv: per-triangle "sliver_flag needle_flag". Детерминированный порядок = порядок граней.
  std::vector<int> sliverFlag(tris.size(), 0);
  std::vector<int> needleFlag(tris.size(), 0);
  std::vector<NeedleRec> needles;
  long slivers = 0;

  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    const Point &pa = v[static_cast<std::size_t>(t.a)];
    const Point &pb = v[static_cast<std::size_t>(t.b)];
    const Point &pc = v[static_cast<std::size_t>(t.c)];
    const double mn = minAngle(pa, pb, pc);
    if (mn < kSliverAngleDeg)
    {
      sliverFlag[f] = 1;
      ++slivers;
    }
    if (mn >= kNeedleAngleDeg)
    {
      continue; // игла строго < 1°
    }

    const std::pair<int, int> se = shortestEdgeIdx(t, v);
    const std::int64_t sl2 = len2(v[static_cast<std::size_t>(se.first)], v[static_cast<std::size_t>(se.second)]);
    const bool conShort = isCon(cmap, se.first, se.second);
    const bool wallShort = isWall(cmap, se.first, se.second);
    // ОБЕ вершины короткого ребра должны быть CONTOUR-провенанса (а НЕ соундинг/стена).
    const bool bothContour = isContour(se.first) && isContour(se.second) && !isSounding(se.first) &&
                             !isSounding(se.second);
    const bool eqDepth = dep[static_cast<std::size_t>(se.first)] == dep[static_cast<std::size_t>(se.second)];
    const bool nearCoincident = sl2 <= kNearGrid * kNearGrid;

    if (conShort && !wallShort && bothContour && eqDepth && nearCoincident)
    {
      needleFlag[f] = 1;
      NeedleRec r;
      r.face = f;
      r.a = t.a;
      r.b = t.b;
      r.c = t.c;
      r.su = se.first;
      r.sv = se.second;
      r.minAngleDeg = mn;
      r.shortLen2 = sl2;
      r.depth = dep[static_cast<std::size_t>(se.first)];
      needles.push_back(r);
    }
  }

  // Худшая игла = минимальный min-угол (ties -> меньший face). Детерминированно.
  std::size_t worst = 0;
  for (std::size_t i = 1; i < needles.size(); ++i)
  {
    if (needles[i].minAngleDeg < needles[worst].minAngleDeg)
    {
      worst = i;
    }
  }

  // --- сайдкар .slv: header + per-triangle flags ---
  {
    std::ofstream slv(argv[2]);
    slv << "SLV " << tris.size() << ' ' << slivers << ' ' << needles.size() << '\n';
    for (std::size_t f = 0; f < tris.size(); ++f)
    {
      slv << sliverFlag[f] << ' ' << needleFlag[f] << '\n';
    }
  }

  // --- сайдкар .needles: подробности каждой иглы + пометка worst (для зум-инсета и аннотаций) ---
  // Формат: "NEEDLES <count> <worstIdx>" затем по строке на иглу:
  //   face a b c su sv minAngle shortLen2 depth | для каждой из 3 вершин: x y depth prov(0=ctr,1=snd,2=wall)
  {
    std::ofstream nf(argv[3]);
    nf << "NEEDLES " << needles.size() << ' ' << (needles.empty() ? -1 : static_cast<long>(worst)) << '\n';
    nf << "SCALE " << chart.scale << ' ' << chart.originX << ' ' << chart.originY << '\n';
    for (const NeedleRec &r : needles)
    {
      nf << r.face << ' ' << r.a << ' ' << r.b << ' ' << r.c << ' ' << r.su << ' ' << r.sv << ' ' << r.minAngleDeg
         << ' ' << r.shortLen2 << ' ' << r.depth;
      for (int idx : {r.a, r.b, r.c})
      {
        const int prov = isSounding(idx) ? 1 : (in.wallNode[static_cast<std::size_t>(idx)] ? 2 : 0);
        nf << ' ' << v[static_cast<std::size_t>(idx)].x << ' ' << v[static_cast<std::size_t>(idx)].y << ' '
           << dep[static_cast<std::size_t>(idx)] << ' ' << prov;
      }
      nf << '\n';
    }
  }

  // --- СКЕПТИК-воркаут худшей иглы в stdout (проверяем определение по фактическим числам) ---
  std::printf("=== needle_slivers: %s ===\n", argv[1]);
  std::printf("verts=%zu faces=%zu slivers(<%.0f°)=%ld needles(<%.0f°)=%zu\n", v.size(), tris.size(), kSliverAngleDeg,
              slivers, kNeedleAngleDeg, needles.size());
  if (needles.empty())
  {
    std::printf("NO needles found by strict definition.\n");
    return 0;
  }
  const NeedleRec &w = needles[worst];
  std::printf("\nWORST NEEDLE: face=%zu minAngle=%.4f° shortEdge=(n%d,n%d) len=%.3f grid-units depth=%.2f m\n", w.face,
              w.minAngleDeg, w.su, w.sv, std::sqrt(static_cast<double>(w.shortLen2)), w.depth);
  const auto dump = [&](int idx, const char *tag) {
    const int prov = isSounding(idx) ? 1 : (in.wallNode[static_cast<std::size_t>(idx)] ? 2 : 0);
    const char *pname = prov == 1 ? "SOUNDING" : (prov == 2 ? "WALL" : "CONTOUR");
    std::printf("  %s n%-7d grid=(%lld,%lld) depth=%.2f prov=%s  contourVtx=%d soundingVtx=%d\n", tag, idx,
                static_cast<long long>(v[static_cast<std::size_t>(idx)].x),
                static_cast<long long>(v[static_cast<std::size_t>(idx)].y), dep[static_cast<std::size_t>(idx)], pname,
                isContour(idx) ? 1 : 0, isSounding(idx) ? 1 : 0);
  };
  // Третья вершина = та, что не на коротком ребре.
  const int apex = (w.a != w.su && w.a != w.sv) ? w.a : ((w.b != w.su && w.b != w.sv) ? w.b : w.c);
  dump(w.su, "shortA ");
  dump(w.sv, "shortB ");
  dump(apex, "apex   ");
  std::printf("\nSKEPTIC checks on WORST needle:\n");
  std::printf("  short edge constrained? %s ; wall? %s\n", isCon(cmap, w.su, w.sv) ? "YES" : "NO",
              isWall(cmap, w.su, w.sv) ? "YES" : "NO");
  std::printf("  both short-edge verts CONTOUR-provenance (not sounding)? %s\n",
              (isContour(w.su) && isContour(w.sv) && !isSounding(w.su) && !isSounding(w.sv)) ? "YES" : "NO");
  std::printf("  equal depth on short edge? %s (%.2f vs %.2f)\n",
              dep[static_cast<std::size_t>(w.su)] == dep[static_cast<std::size_t>(w.sv)] ? "YES" : "NO",
              dep[static_cast<std::size_t>(w.su)], dep[static_cast<std::size_t>(w.sv)]);
  std::printf("  min-angle < 1°? %s (%.4f°)\n", w.minAngleDeg < 1.0 ? "YES" : "NO", w.minAngleDeg);
  std::printf("  short-edge length = %.3f grid-units (near-coincident, <= %lld)? %s\n",
              std::sqrt(static_cast<double>(w.shortLen2)), static_cast<long long>(kNearGrid),
              w.shortLen2 <= kNearGrid * kNearGrid ? "YES" : "NO");
  std::printf("\nwrote %s (slv sidecar) and %s (needle detail)\n", argv[2], argv[3]);
  return 0;
}
