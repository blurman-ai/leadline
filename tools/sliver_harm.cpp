// ВРЕД остатка щепок ПРОДУКТУ (080): искажает ли apex-PINNED щепка СИНТЕТИЧЕСКИЕ изобаты Стадии 3?
// Прямой замер НА ОСТАТКЕ (после refineSliverClustersIter), НЕ перенос benign-чисел из sliver_classify —
// там ДРУГАЯ популяция («длинное ребро на контуре» ≠ «апекс на контуре»), склейка = необоснованный прыжок.
// Классификация щепки (apex-PINNED vs FREE, span-бакет) — РОВНО как в sliver_residue.cpp.
// Замер: на ФИНАЛЬНОМ меше гоним contourLevels на уровнях чарта и считаем, сколько отрезков изобат падает
// ВНУТРЬ грани каждого класса (по s.face) — как в sliver_classify.cpp. ИНСТРУМЕНТ (ungated), ядро не трогаем.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "preprocess/contour_collapse.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinAngleDeg = 10.0;
constexpr double kSpanEps = 1e-3;

double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x), uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x), vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

int apexVertex(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  const double aa = angleAt(a, b, c), ab = angleAt(b, c, a), ac = angleAt(c, a, b);
  if (aa <= ab && aa <= ac)
  {
    return t.a;
  }
  return (ab <= ac) ? t.b : t.c;
}

std::vector<bool> fixedMask(const CdtInput &in)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &c : in.constraints)
  {
    mask[static_cast<std::size_t>(c.u)] = true;
    mask[static_cast<std::size_t>(c.v)] = true;
  }
  return mask;
}

double triSpan(const Triangle &t, const std::vector<double> &d)
{
  const double da = d[static_cast<std::size_t>(t.a)], db = d[static_cast<std::size_t>(t.b)];
  const double dc = d[static_cast<std::size_t>(t.c)];
  return std::max({da, db, dc}) - std::min({da, db, dc});
}

double triMinAngle(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

// Класс грани по индексу: kNonSliver / kPinned / kFree<bucket>. Бакет span как в sliver_residue.
enum class FaceClass
{
  NonSliver,
  Pinned,
  FreeLt05,
  Free05_2,
  Free2_5,
  FreeGt5
};

FaceClass freeBucket(double s)
{
  if (s < 0.5)
  {
    return FaceClass::FreeLt05;
  }
  if (s < 2.0)
  {
    return FaceClass::Free05_2;
  }
  return (s < 5.0) ? FaceClass::Free2_5 : FaceClass::FreeGt5;
}

FaceClass classifyFace(const Triangle &t, const Triangulation &m, const CdtInput &in, const std::vector<bool> &fixed)
{
  if (triMinAngle(t, m) >= kMinAngleDeg || triSpan(t, in.depth) <= kSpanEps)
  {
    return FaceClass::NonSliver;
  }
  if (fixed[static_cast<std::size_t>(apexVertex(t, m))])
  {
    return FaceClass::Pinned;
  }
  return freeBucket(triSpan(t, in.depth));
}

// Отрезки изобат по классу грани-источника + всего щепок каждого класса (знаменатель «вреда на щепку»).
struct Harm
{
  std::array<long, 6> isoSeg{}; // индексируется по static_cast<int>(FaceClass)
  std::array<long, 6> faces{};
  long isoTotal = 0;
  long pinnedThrough = 0; // отрезков в PINNED, где уровень СТРОГО рассекает грань (не по контурному ребру)
  long pinnedOnEdge = 0; // отрезков в PINNED, где уровень == глубине ≥2 вершин (изобата по самому контуру)
};

// СТРОГО рассекает ли уровень грань (level строго между min и max глубин вершин)? Если нет — изобата
// идёт по ребру/вершине грани (level совпал с глубиной вершины контура) = по уже нанесённому контуру.
bool levelStrictlyThrough(const Triangle &t, const std::vector<double> &d, double level)
{
  const double dmin =
      std::min({d[static_cast<std::size_t>(t.a)], d[static_cast<std::size_t>(t.b)], d[static_cast<std::size_t>(t.c)]});
  const double dmax =
      std::max({d[static_cast<std::size_t>(t.a)], d[static_cast<std::size_t>(t.b)], d[static_cast<std::size_t>(t.c)]});
  return level > dmin && level < dmax;
}

std::vector<FaceClass> classifyMesh(const Triangulation &m, const CdtInput &in, Harm &h)
{
  const std::vector<bool> fixed = fixedMask(in);
  std::vector<FaceClass> fc(m.triangles.size());
  for (std::size_t i = 0; i < m.triangles.size(); ++i)
  {
    fc[i] = classifyFace(m.triangles[i], m, in, fixed);
    ++h.faces[static_cast<std::size_t>(fc[i])];
  }
  return fc;
}

void tallyIsobaths(const TinField &tin, const std::vector<double> &levels, const std::vector<FaceClass> &fc, Harm &h)
{
  const std::vector<IsoLevel> iso = contourLevels(tin, levels);
  for (const IsoLevel &lvl : iso)
  {
    for (const IsoSeg &s : lvl.segs)
    {
      ++h.isoTotal;
      const std::size_t f = static_cast<std::size_t>(s.face);
      const FaceClass c = (f < fc.size()) ? fc[f] : FaceClass::NonSliver;
      ++h.isoSeg[static_cast<std::size_t>(c)];
      if (c == FaceClass::Pinned)
      {
        const bool through = levelStrictlyThrough(tin.ct.mesh.triangles[f], tin.depth, lvl.level);
        (through ? h.pinnedThrough : h.pinnedOnEdge) += 1;
      }
    }
  }
}

std::vector<double> chartLevels(const SparseChart &chart)
{
  std::vector<double> levels;
  for (const Contour &c : chart.contours)
  {
    levels.push_back(c.level);
  }
  std::sort(levels.begin(), levels.end());
  levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
  return levels;
}

void report(const std::string &name, const Harm &h)
{
  const long pin = h.isoSeg[static_cast<std::size_t>(FaceClass::Pinned)];
  const long fl = h.isoSeg[static_cast<std::size_t>(FaceClass::FreeLt05)];
  const long f2 = h.isoSeg[static_cast<std::size_t>(FaceClass::Free05_2)];
  const long f25 = h.isoSeg[static_cast<std::size_t>(FaceClass::Free2_5)];
  const long fg = h.isoSeg[static_cast<std::size_t>(FaceClass::FreeGt5)];
  const long ns = h.isoSeg[static_cast<std::size_t>(FaceClass::NonSliver)];
  std::printf("%-10s изобат-отрезков=%ld | PINNED=%ld  FREE[<0.5=%ld 0.5-2=%ld 2-5=%ld >5=%ld]  не-щепки=%ld\n",
              name.c_str(), h.isoTotal, pin, fl, f2, f25, fg, ns);
  std::printf(
      "           (щепок класса: PINNED=%ld  FREE<0.5=%ld 0.5-2=%ld 2-5=%ld >5=%ld)\n",
      h.faces[static_cast<std::size_t>(FaceClass::Pinned)], h.faces[static_cast<std::size_t>(FaceClass::FreeLt05)],
      h.faces[static_cast<std::size_t>(FaceClass::Free05_2)], h.faces[static_cast<std::size_t>(FaceClass::Free2_5)],
      h.faces[static_cast<std::size_t>(FaceClass::FreeGt5)]);
  std::printf("           PINNED-отрезки: СТРОГО рассекают грань=%ld (продуктовый вред)  по контурному ребру=%ld\n",
              h.pinnedThrough, h.pinnedOnEdge);
}

// Скептик-дамп: первые N PINNED-щепок, в которые ВСЁ-ТАКИ попал отрезок изобаты (если такие есть) —
// иначе первые N PINNED-щепок вообще, с глубинами вершин и ближайшим уровнем. Координаты в grid-единицах.
double nearestLevel(const std::vector<double> &levels, double d)
{
  double best = levels.empty() ? 0.0 : levels[0];
  for (const double L : levels)
  {
    if (std::fabs(L - d) < std::fabs(best - d))
    {
      best = L;
    }
  }
  return best;
}

void dumpPinned(const Triangulation &m, const CdtInput &in, const std::vector<FaceClass> &fc,
                const std::vector<double> &levels, int want)
{
  int shown = 0;
  for (std::size_t i = 0; i < m.triangles.size() && shown < want; ++i)
  {
    if (fc[i] != FaceClass::Pinned)
    {
      continue;
    }
    const Triangle &t = m.triangles[i];
    const double da = in.depth[static_cast<std::size_t>(t.a)], db = in.depth[static_cast<std::size_t>(t.b)];
    const double dc = in.depth[static_cast<std::size_t>(t.c)];
    const double dmin = std::min({da, db, dc}), dmax = std::max({da, db, dc});
    bool crosses = false;
    for (const double L : levels)
    {
      crosses = crosses || (L > dmin && L < dmax);
    }
    std::printf("  PINNED f%zu: d=[%.2f %.2f %.2f] span=%.2f ближ.уровень=%.1f изобата-внутри=%s\n", i, da, db, dc,
                dmax - dmin, nearestLevel(levels, (dmin + dmax) / 2.0), crosses ? "ДА" : "нет");
    ++shown;
  }
}

void runChart(const std::string &path, bool dump)
{
  const SparseChart chart = readChart(path);
  CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation baseCT = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(baseCT), in);
  CdtInput aug = refineSliverClustersIter(in, kMinAngleDeg, 30.0, 0.05, 12);
  ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
  resolveWallNodeDepth(buildDcel(afterCT), aug);

  const std::vector<double> levels = chartLevels(chart);
  const TinField tin = buildTinField(afterCT, aug.depth);

  Harm h;
  const std::vector<FaceClass> fc = classifyMesh(afterCT.mesh, aug, h);
  tallyIsobaths(tin, levels, fc, h);

  std::string name(path);
  name = name.substr(name.find_last_of('/') + 1);
  report(name, h);
  if (dump)
  {
    dumpPinned(afterCT.mesh, aug, fc, levels, 5);
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_harm [--dump] <chart> [chart...]\n");
    return 2;
  }
  std::printf("ВРЕД остатка щепок: куда падают СИНТЕТИЧЕСКИЕ изобаты (contourLevels на уровнях чарта)?\n");
  std::printf("Класс грани = apex-PINNED / FREE(span-бакет) / не-щепка, РОВНО как sliver_residue.\n\n");
  bool dump = false;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg(argv[i]);
    if (arg == "--dump")
    {
      dump = true;
      continue;
    }
    try
    {
      runChart(arg, dump);
    }
    catch (const std::exception &e)
    {
      std::fprintf(stderr, "%s: %s\n", argv[i], e.what());
    }
  }
  return 0;
}
