#pragma once

#include <array>

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Локальная форма по ЗНАКУ морфологии. Знак даёт plan-кривизна; форма (вытянутая ↔ замкнутая) — по
// ПРОФИЛЮ замыкания вокруг точки: канал/гребень закрываются по одной оси и открыты по другой, яма/банка
// замкнуты во все стороны (Wood 1996). Профиль снимается в kCorridorDirs ФИКСИРОВАННЫХ направлениях —
// независимо от ориентации (на разреженных данных ось structure tensor переворачивается, проба #103).
enum class Corridor
{
  Slope, // |kc|≤τ или не замыкается ни по одной оси -> транзитный склон, ничего не достраивать
  Channel, // kc<0, замкнуто поперёк, открыто вдоль -> русло (вытянутый трог)
  Pit,     // kc<0 и замкнуто во все стороны -> яма/котловина
  Ridge, // kc>0, замкнуто поперёк, открыто вдоль -> гребень (вытянутая мель)
  Bank // kc>0 и замкнуто во все стороны -> банка/шоал
};

// Число направлений профиля замыкания (полный круг). Чётное — чтобы делиться на противоположные пары.
constexpr int kCorridorDirs = 8;

// Калиброванные пороги классификатора (DECISIONS, стоп-флаг 051).
struct CorridorParams
{
  double tau = 0.05;  // |kc| ниже -> склон
  double probe = 1.5; // дистанция зонда = probe × средняя длина ребра грани (адаптивный масштаб)
  double closeFrac = 0.2; // пара осей «замкнута», если обе её пробы > closeFrac × сильнейшего замыкания
  double roundness = 0.3; // яма/банка: замкнуты ВСЕ пары И min/max замыкания ≥ roundness (иначе вытянуто)
  int minPairsJudge = 2; // < этого определённых пар (остальные вне оболочки) -> судить нечем, склон
  int minPairsClosed = 3; // «замкнуто во все стороны» требует не меньше стольких замкнутых пар (из 4)
};

// Неизменяемый вид на меш + поле анизотропии — чтобы не таскать три ссылки по отдельности.
struct CorridorView
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

// Классифицировать грань face в точке q. Знаковая plan-кривизна даёт кандидата (вогнуто kc<0 /
// выпукло kc>0); профиль замыкания в kCorridorDirs направлениях разделяет замкнутую форму (яма/банка)
// от вытянутой (канал/гребень) и от склона. Источник: Wood 1996 (морфометрическая классификация по
// локальной форме), Peckham 2011 (согласованный знак пары изолиний). См. DECISIONS 051.
[[nodiscard]] Corridor classifyCorridor(const CorridorView &view, int face, Point q, const CorridorParams &params = {});

// Сырьё за меткой: знаковая кривизна, центр, дистанция зонда и closure-drop в каждом из kCorridorDirs
// направлений (NAN = направление вне выпуклой оболочки). drop>0 — поверхность «закрывается» в эту
// сторону (мелеет при kc<0 / углубляется при kc>0). Выставлено для пробы #103 — судить по числам, не
// верить enum-у. Направление k под углом 2π·k/kCorridorDirs от оси X.
struct CorridorProbe
{
  double kc;   // plan-кривизна в q
  double zc;   // глубина центра (baryDepth)
  double step; // дистанция зонда (grid-единицы)
  std::array<double, kCorridorDirs> drop;
  Corridor label;
};

// Та же классификация, но с возвратом измерений (единый источник истины: classifyCorridor =
// classifyCorridorProbe(...).label).
[[nodiscard]] CorridorProbe classifyCorridorProbe(const CorridorView &view, int face, Point q,
                                                  const CorridorParams &params = {});

// Агрегаты профиля замыкания — для решения и для печати пробы (единый источник, без дубля логики).
struct ClosureStats
{
  int nValid;       // направлений внутри оболочки
  int nPairs;       // противоположных пар, обе пробы которых определены
  int nClosedPairs; // из них пар, замкнутых с обеих сторон (> closeFrac × max)
  double minDrop;   // слабейший drop среди valid
  double maxDrop;   // сильнейший drop
  double aniso; // minDrop/maxDrop (≈1 — замкнуто во все стороны, ≈0/<0 — вытянуто/открыто)
};

[[nodiscard]] ClosureStats closureStats(const CorridorProbe &p, double closeFrac = 0.2);

} // namespace leadline
