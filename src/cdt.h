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

} // namespace leadline
