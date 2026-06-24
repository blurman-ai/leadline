#pragma once

#include <vector>

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "seabed.h"
#include "tin_field.h"
#include "truth_field.h"

namespace leadline
{

enum class Region
{
  Channel,
  Bank,
  Slope,
  Wall
};

struct ErrorStats
{
  double rmse = 0.0;
  double meanAbs = 0.0;
  double maxAbs = 0.0;
  int n = 0;
};

struct RegionReport
{
  Region region;
  ErrorStats naive;
  ErrorStats geomorph;
  double reductionPct = 0.0; // (rmse_naive − rmse_geomorph)/rmse_naive · 100
};

// Вход валидации (ссылки — переживают вызов). Маска регионов берётся из SeabedParams ТОЛЬКО на
// этой, truth-стороне; в geomorph/ и interpolate/ она недостижима (правда не становится входом).
struct ValidationInput
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
  const TruthField &truth;
  const Quantizer &quant;
  const SeabedParams &params;
  // Прорежает выборку узлов правды (детерминированный страйд); 1 = все узлы. Влияет только на
  // плотность сэмплирования метрик, не на знак/детерминизм. Для дешёвых finiteness/детерминизм-проверок.
  int sampleStride = 1;
};

// Регион точки мира по аналитическим параметрам дна (truth-side).
[[nodiscard]] Region regionOf(const SeabedParams &p, double wx, double wy);

// Сэмплировать наив (P1) и геоморф (aniso) в каждом узле правды внутри оболочки; ошибки vs truth
// накопить по регионам -> RMSE/meanAbs/maxAbs + reductionPct. Детерминировано.
[[nodiscard]] std::vector<RegionReport> regionReports(const ValidationInput &in);

// Одна held-out точка кросс-валидации на РЕАЛЬНОМ чарте: исключённый из входа соундинг как
// независимая правда + значения наив(P1) и геоморф(Stage-4) поверхностей в той же точке.
// Truth-сторона (SeabedParams/регионы) недоступна на реальной карте, поэтому правда — сам
// исключённый соундинг, а сравнение чисто по-точечное.
struct HeldOutSample
{
  double truth = 0.0;
  double naive = 0.0;
  double geomorph = 0.0;
};

// Сводка кросс-валидации: RMSE/meanAbs/maxAbs наив vs геоморф + reductionPct по held-out точкам.
struct HeldOutReport
{
  ErrorStats naive;
  ErrorStats geomorph;
  double reductionPct = 0.0;
};

// Свести held-out точки в RMSE наив/геоморф + reductionPct. Чистая метрика над уже
// насэмплированными значениями (логика сэмплинга/локализации — на стороне инструмента).
[[nodiscard]] HeldOutReport heldOutReport(const std::vector<HeldOutSample> &samples);

} // namespace leadline
