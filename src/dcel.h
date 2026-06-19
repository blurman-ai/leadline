#pragma once

#include <vector>

#include "cdt.h"
#include "point.h"

namespace leadline
{

// Полуребро DCEL: направленное ребро, ограничивающее одну грань (треугольник). twin — обратное
// полуребро (или -1 на границе выпуклой оболочки); next — следующее по обходу грани (CCW).
struct HalfEdge
{
  int origin = -1; // вершина-начало
  int twin = -1;   // обратное полуребро, -1 на границе
  int next = -1;   // следующее полуребро грани
  int face = -1;   // индекс треугольника
  bool constrained = false;
  bool wall = false; // break-edge: смежность через него разорвана (neighborFace -> -1)
};

// Half-edge структура над триангуляцией. Грань k — это треугольник k; её три полуребра —
// 3k, 3k+1, 3k+2. Владеет смежностью для нижестоящих стадий (градиент/поток/контуринг по TIN).
struct Dcel
{
  std::vector<Point> vertices;
  std::vector<HalfEdge> halfEdges;
};

// Построить DCEL из constrained-триангуляции (переносит флаги constrained/wall на полурёбра).
Dcel buildDcel(const ConstrainedTriangulation &ct);

// Вершина-конец полуребра he (= начало его next).
[[nodiscard]] int halfEdgeDest(const Dcel &dcel, int he);

// Грань за полуребром he с учётом стен: -1, если he — стена (барьер) или граница оболочки.
[[nodiscard]] int neighborFace(const Dcel &dcel, int he);

} // namespace leadline
