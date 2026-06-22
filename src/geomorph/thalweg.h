#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

enum class CriticalKind
{
  Regular,
  Pit, // локальный минимум elevation (= макс. глубина) — дно русла, исток тальвега
  Peak, // локальный максимум elevation (= мин. глубина) — верх гребня/банки
  Saddle
};

struct CriticalPoint
{
  int vertex = -1;
  CriticalKind kind = CriticalKind::Regular;
};

// Критические точки рельефа (Морс) обходом 1-кольца half-edge: alternation-count знаков высоты соседей
// (elevation = −depth; tie-break по индексу вершины = simulation of simplicity, нет нулевых знаков).
// Число смен знака по кольцу: 0 → экстремум (Pit, если все соседи выше / Peak, если ниже); 2 → Regular;
// ≥4 → Saddle. Граничные вершины (открытый веер half-edge) → Regular. Детерминирован.
// Источник: Peucker & Douglas (1975), surface-specific points; критические точки на PL-поверхности.
[[nodiscard]] std::vector<CriticalPoint> classifyCritical(const TinField &tin, const Dcel &dcel);

// Линия тальвега (канал, isChannel=true) или гребня (false) как путь по вершинам TIN.
struct SurfacePath
{
  std::vector<int> vertices;
  bool isChannel = true;
};

// Сеть тальвегов/гребней: из каждого седла — слоуплайн обходом РЁБЕР TIN (steepest descent к питу = канал,
// steepest ascent к пику = гребень). Грубая сеть по рёбрам (Pfaltz 1976, surface network); гладкая
// трассировка по граням (Orlandini-Moretti 2014, без зубцов) — следующий шаг (028b-smooth). Детерминирован.
[[nodiscard]] std::vector<SurfacePath> traceNetwork(const TinField &tin, const Dcel &dcel);

} // namespace leadline
