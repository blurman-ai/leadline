#pragma once

#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// Замкнутое кольцо изобаты одного уровня (сшитое из marching-отрезков чарта). ring — вершины по
// порядку, замкнуты (последняя соединяется с первой).
struct ContourLoop
{
  double level = 0.0;
  std::vector<Point> ring;
};

// Сшить отрезки контуров чарта в ЗАМКНУТЫЕ петли (открытые цепочки — на границе домена — отбрасываем).
// Детерминирован (обход по порядку отрезков). Эндпоинты совпадают точно (целочисленная сетка).
[[nodiscard]] std::vector<ContourLoop> stitchLoops(const SparseChart &chart);

// Точка p внутри кольца (ray casting, нечётное число пересечений). Граница — поведение не специфицируем.
[[nodiscard]] bool pointInLoop(const std::vector<Point> &ring, Point p);

} // namespace leadline
