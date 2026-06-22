#pragma once

#include <memory>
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

// --- Инкрементальная локальная вставка (задача 078) ---------------------------------------
// Долгоживущая ручка над Делоне-сеткой: super-triangle и смежность 076 ЖИВУТ между вставками,
// так что вставка одной точки = walk-locate + BFS-каверна + веер локально, без rebuild с нуля.
// Семантика: множество треугольников после серии insertVertex(...) совпадает с delaunay() по тем
// же точкам (Делоне уникальна вне ко-круговых вырождений; порядок вставки тот же). Реализация
// в .cpp (PImpl, чтобы не тащить Builder/предикаты в заголовок).
class IncrementalDelaunay
{
public:
  // Построить начальную сетку по seed-точкам (как delaunay): super-triangle добавлен и хранится.
  explicit IncrementalDelaunay(const std::vector<Point> &seed);
  ~IncrementalDelaunay();

  IncrementalDelaunay(const IncrementalDelaunay &) = delete;
  IncrementalDelaunay &operator=(const IncrementalDelaunay &) = delete;

  // Вставить ОДНУ точку локально в существующую сетку; вернуть индекс новой вершины.
  // Точка обязана быть целочисленной и строго внутри текущей выпуклой оболочки seed-точек.
  int insertVertex(const Point &p);

  // Снимок: только исходные вершины (super-triangle снят), CCW-треугольники без super-вершин.
  [[nodiscard]] Triangulation snapshot() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace leadline
