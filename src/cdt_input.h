#pragma once

#include <vector>

#include "cdt.h"
#include "chart.h"
#include "point.h"

namespace leadline
{

// Вход constrained-триангуляции, собранный из разреженного чарта: узлы (соундинги + вершины
// контуров, дедуплицированные по точной координате) и ограничения (сегменты контуров —
// обычные; звенья стен — wall). Индексы в constraints ссылаются на nodes.
struct CdtInput
{
  std::vector<Point> nodes;
  std::vector<double> depth; // глубина узла: соундинг / уровень контура / 0 у стены (z — Стадия 3)
  std::vector<ConstraintSegment> constraints;
};

// Собрать вход CDT из чарта. Дедуп по координате склеивает общие концы соседних сегментов.
CdtInput cdtInputFromChart(const SparseChart &chart);

} // namespace leadline
