#pragma once

#include <vector>

#include "cdt.h"
#include "chart.h"
#include "dcel.h"
#include "point.h"

namespace leadline
{

// Вход constrained-триангуляции, собранный из разреженного чарта: узлы (соундинги + вершины
// контуров, дедуплицированные по точной координате) и ограничения (сегменты контуров —
// обычные; звенья стен — wall). Индексы в constraints ссылаются на nodes.
struct CdtInput
{
  std::vector<Point> nodes;
  std::vector<double> depth; // глубина узла: соундинг / уровень контура / 0 у стены (см. resolve)
  std::vector<bool> wallNode; // true у узла, ВПЕРВЫЕ созданного стеной (глубина — заглушка 0)
  std::vector<ConstraintSegment> constraints;
};

// Собрать вход CDT из чарта. Дедуп по координате склеивает общие концы соседних сегментов.
CdtInput cdtInputFromChart(const SparseChart &chart);

// Заменить заглушку-0 у узлов стены глубиной ближайшего НЕ-стенного соседа по one-ring DCEL
// (квадрат длины ребра; ties -> меньший индекс). Иначе 0 в глубокой воде даёт ложный «шип».
// Детерминировано, из чарта (не truth). dcel.vertices должны совпадать с in.nodes по индексам.
void resolveWallNodeDepth(const Dcel &dcel, CdtInput &in);

} // namespace leadline
