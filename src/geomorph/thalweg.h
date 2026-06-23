#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/flow_accum.h"
#include "interpolate/aniso_estimator.h"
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

// traceNetwork с триммингом КОНЦОВ каждой линии до участка, проходящего ДВОЙНОЙ type-gate: локальная
// поперечная выпуклость (lowerFrac: гребень — локальный максимум, канал — минимум; Peucker-Douglas 1975,
// прокси dispersal/drainage-area вместо ещё нереализованного 025) И знак плановой кривизны (κc<0 канал,
// κc>0 гребень; Hooshyar 2016). Это срезает спурийный хвост: восходящие сепаратрисы канальных сёдел лезут
// по СТЕНКАМ русла — их start-вершины локальные низины, gate их отсекает. Линия отбрасывается, если ядро
// < minCoreVertices. Детерминирован. af — то же поле, что у поверхности Стадии 4.
[[nodiscard]] std::vector<SurfacePath> traceNetworkPruned(const TinField &tin, const Dcel &dcel, const AnisoField &af,
                                                          int minCoreVertices = 3);

// Гладкая (недисперсная) трасса слоуплайна: полилиния точек, каждая на ребре грани либо строго внутри неё.
// Параллельна vertices исходного SurfacePath: face[k] — грань, в которой ведётся отрезок к pts[k] (для
// containment-проверки exact orient2d).
struct SmoothPath
{
  std::vector<Point> pts;
  std::vector<int> face; // face.size() == pts.size(); face[k] — грань-контейнер точки pts[k]
  bool isChannel = true;
};

// Face-based слоуплайн поверх vertex-пути: вместо прыжков вершина→вершина (дисперсные D8-зубцы) ведёт точку
// ПО ГРАНЯМ в направлении истинного ската (faceFlowDirection), пересекая рёбра. Точку перехода через ребро
// выбирает, минимизируя НАКОПЛЕННОЕ поперечное отклонение Σ|TD| от линии ската — недисперсная трассировка
// D8-LTD (Orlandini & Moretti 2014, аналитический базис слоуплайнов в DEM; досье §6.2). Новые точки —
// строго внутри граней / на рёбрах (snap-round на грид ≤1 клетки, exact orient2d containment); оригиналы
// (концы-вершины пути) immutable. Детерминирован.
[[nodiscard]] std::vector<SmoothPath> smoothNetwork(const TinField &tin, const Dcel &dcel,
                                                    const std::vector<SurfacePath> &net);

// Per-vertex накопление = макс по инцидентным граням (af.incident). Из flowAccumulate на ПРЯМОЙ поверхности
// = drainage-area; на ИНВЕРТИРОВАННОЙ глубине = dispersal-area.
[[nodiscard]] std::vector<double> vertexAccum(const FlowAccum &fa, const AnisoField &af);

// Прунинг сети по significance (Moretti & Orlandini 2023): канал держим, если drainage-area вдоль линии
// (медиана по внутренним вершинам) ≥ minArea; гребень — если dispersal-area ≥ minArea. Заменяет
// prominence-прокси из traceNetworkPruned РЕАЛЬНОЙ мерой — добивает фланговые slope-lines (низкая
// dispersal-area), которые prominence не убрала (JOURNEY §50). drainageVert/dispersalVert — из vertexAccum.
[[nodiscard]] std::vector<SurfacePath> pruneBySignificance(const std::vector<SurfacePath> &net,
                                                           const std::vector<double> &drainageVert,
                                                           const std::vector<double> &dispersalVert, double minArea);

} // namespace leadline
