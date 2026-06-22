#include <cstdint>
#include <vector>

#include "cdt_input.h"
#include "preprocess/contour_collapse.h"
#include "test_harness.h"

using leadline::CdtInput;
using leadline::collapseContourNeedles;
using leadline::CollapseResult;
using leadline::ConstraintSegment;
using leadline::Point;

namespace
{

// Узел: координата + глубина (+ wall-флаг по умолчанию false).
void addNode(CdtInput &in, std::int64_t x, std::int64_t y, double d, bool wall = false)
{
  in.nodes.push_back(Point{x, y});
  in.depth.push_back(d);
  in.wallNode.push_back(wall);
}

bool hasDegenerateConstraint(const CdtInput &in)
{
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.u == c.v)
    {
      return true;
    }
  }
  return false;
}

} // namespace

// Субпиксельная игла (пара контурных вершин на расстоянии Чебышёв 1) сливается в один узел,
// вырожденное ребро исчезает, остальная полилиния цела.
LL_TEST(collapse_merges_subpixel_needle)
{
  CdtInput in;
  addNode(in, 0, 0, 10.0);   // 0
  addNode(in, 100, 1, 10.0); // 1  (игла с 2: дельта (1,0))
  addNode(in, 101, 1, 10.0); // 2
  addNode(in, 200, 0, 10.0); // 3
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{1, 2, false}, ConstraintSegment{2, 3, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 1);
  CHECK(r.stats.maxDisplacement == 1);
  CHECK(r.input.nodes.size() == 3); // 1 и 2 слиты -> 3 узла
  CHECK(!hasDegenerateConstraint(r.input));
  CHECK(r.input.constraints.size() == 2); // вырожденное (1-2) отброшено
}

// Любое смещение оригинала <= 1 клетки (Чебышёв).
LL_TEST(collapse_displacement_within_one_cell)
{
  CdtInput in;
  addNode(in, 0, 0, 5.0);
  addNode(in, 1, 1, 5.0); // Чебышёв 1 от узла 0
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 1);
  CHECK(r.stats.maxDisplacement <= 1);
  CHECK(r.input.nodes.size() == 1);
}

// Пара дальше 1 клетки НЕ сливается (Чебышёв 2).
LL_TEST(collapse_leaves_far_pair)
{
  CdtInput in;
  addNode(in, 0, 0, 5.0);
  addNode(in, 2, 0, 5.0); // Чебышёв 2
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
  CHECK(r.input.nodes.size() == 2);
}

// Стенное ребро не сливается, даже если концы почти совпадают.
LL_TEST(collapse_ignores_wall_edges)
{
  CdtInput in;
  addNode(in, 0, 0, 0.0, true);
  addNode(in, 1, 0, 0.0, true);
  in.constraints = {ConstraintSegment{0, 1, true}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
  CHECK(r.input.nodes.size() == 2);
}

// Разные уровни глубины не сливаются (это не одна и та же изобата).
LL_TEST(collapse_ignores_unequal_depth)
{
  CdtInput in;
  addNode(in, 0, 0, 10.0);
  addNode(in, 1, 0, 15.0);
  in.constraints = {ConstraintSegment{0, 1, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.stats.mergedPairs == 0);
}

// Цепочка из трёх близких вершин: за один проход сливается лишь одна пара -> контур не
// схлопывается в точку (>=2 узла остаются), смещение <= 1.
LL_TEST(collapse_does_not_collapse_chain_to_point)
{
  CdtInput in;
  addNode(in, 0, 0, 7.0);
  addNode(in, 1, 0, 7.0);
  addNode(in, 2, 0, 7.0);
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{1, 2, false}};

  const CollapseResult r = collapseContourNeedles(in);
  CHECK(r.input.nodes.size() >= 2);
  CHECK(r.stats.maxDisplacement <= 1);
}

// Детерминизм: повторный прогон на том же входе даёт идентичный результат.
LL_TEST(collapse_is_deterministic)
{
  CdtInput in;
  addNode(in, 0, 0, 3.0);
  addNode(in, 1, 0, 3.0);
  addNode(in, 50, 50, 3.0);
  addNode(in, 51, 50, 3.0);
  in.constraints = {ConstraintSegment{0, 1, false}, ConstraintSegment{2, 3, false}};

  const CollapseResult a = collapseContourNeedles(in);
  const CollapseResult b = collapseContourNeedles(in);
  CHECK(a.stats.mergedPairs == b.stats.mergedPairs);
  CHECK(a.input.nodes.size() == b.input.nodes.size());
  for (std::size_t i = 0; i < a.input.nodes.size(); ++i)
  {
    CHECK(a.input.nodes[i].x == b.input.nodes[i].x);
    CHECK(a.input.nodes[i].y == b.input.nodes[i].y);
  }
}
