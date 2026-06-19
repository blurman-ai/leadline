#pragma once

#include <vector>

#include "point.h"

namespace leadline
{

// Треугольник как тройка индексов в массив вершин (ориентирован против часовой, CCW).
struct Triangle
{
  int a = 0;
  int b = 0;
  int c = 0;
};

struct Triangulation
{
  std::vector<Point> vertices;
  std::vector<Triangle> triangles;
};

// Делоне-триангуляция набора точек (Bowyer–Watson) на точных предикатах (orient2d/inCircle).
// Super-triangle добавляется и удаляется; результат содержит только исходные вершины.
// Точки должны лежать в пределах kGridMax (см. grid.h). Это пока БЕЗ ограничений (CDT и стены —
// следующий шаг Стадии 2).
Triangulation delaunay(const std::vector<Point> &points);

// Ограничение: ребро между двумя СУЩЕСТВУЮЩИМИ вершинами (индексы в points), обязанное
// присутствовать в TIN. wall=true помечает break-edge (стена/причал) — на нём DCEL рвёт
// смежность (Стадия 2). Концы — существующие вершины, новых точек вставка не вводит.
struct ConstraintSegment
{
  int u = 0;
  int v = 0;
  bool wall = false;
};

// Триангуляция + рёбра, помеченные constrained (после вставки и возможного дробления на
// коллинеарных вершинах). constrained перечисляет фактические рёбра TIN, не исходные отрезки.
struct ConstrainedTriangulation
{
  Triangulation mesh;
  std::vector<ConstraintSegment> constrained;
};

// Constrained Delaunay (Anglada, см. DECISIONS): вершины immutable, каждый отрезок constraints
// присутствует как объединение рёбер; вне ограничений — Делоне. Пересекающиеся ограничения
// (потребовали бы построенной точки) НЕ поддержаны — детект → исключение (v1: один чарт).
ConstrainedTriangulation delaunayConstrained(const std::vector<Point> &points,
                                             const std::vector<ConstraintSegment> &constraints);

} // namespace leadline
