#pragma once

#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "tin_field.h"

namespace leadline
{

// Параметры уплотнения изобат (082). interval — базовый шаг между источник-уровнями;
// maxDepth — depth-cap (ДЕФОЛТ 50 м, глубже не уплотняем — данных мало, см. DECISIONS);
// denseEdgeM/sparseEdgeM — пороги прокси-плотности (средняя длина ребра TIN в мировых
// метрах): где локальная грань крупнее sparseEdgeM, локальный шаг прорежается до ×maxStride.
struct DensifyParams
{
  double interval = 1.0;
  double maxDepth = 50.0;
  double denseEdgeM = 50.0;
  double sparseEdgeM = 500.0;
  int maxStride = 8;
};

// Базовые уровни СТРОГО между соседними источник-уровнями чарта (шаг interval),
// отфильтрованные depth-cap'ом (уровень > maxDepth не эмитим). Источник-уровни не
// переэмитятся. Глобальный список — основа решётки для density-adaptive прореживания.
std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p);

// Локальный stride грани face по прокси-плотности (mean-edge в мировых метрах через scale):
// 1 на плотных гранях, до maxStride на разреженных. Детерминированно (целое из линейной шкалы).
[[nodiscard]] int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p);

// Density-adaptive уплотнение: режет TIN по базовым уровням, но на каждой грани оставляет
// только уровни, чей порядковый номер в решётке кратен локальному stride грани. Bracket
// держится (изобата всё ещё строго между угловыми глубинами грани). Детерминированно.
std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels);

} // namespace leadline
