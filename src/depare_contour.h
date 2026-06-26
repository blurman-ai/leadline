#pragma once

#include <vector>

#include "chart.h"
#include "contour_extract.h"

namespace leadline
{

// Восстановить изобаты из депт-арей (DEPARE), когда явных DEPCNT в чарте нет/мало.
// Ребро, ОБЩЕЕ ровно для двух арей с диапазонами [a,b] и [b,c], — изобата уровня
// b = min(DRVAL2) = max(DRVAL1) (IHO S-57 UOC ed.4.1.0 §5.4.3; S-58 ed.6.1.0 Check 1771).
// Односторонние рёбра (берег/рамка) и рёбра с нестыкующимися диапазонами (S-58 Check 44)
// изобат НЕ дают. Сопоставление рёбер — точное целочисленное (концы на сетке), без допусков.
std::vector<Contour> contoursFromDepare(const std::vector<DeparePolygon> &depare);

} // namespace leadline
