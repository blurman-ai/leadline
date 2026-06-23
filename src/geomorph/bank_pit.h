#pragma once

#include <vector>

#include "chart.h"
#include "dcel.h"
#include "geomorph/contour_loop.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Кандидат банки/ямы по «плоской грани»: 3 вершины РАВНОГО уровня (один контур) → через грань изобата
// не идёт = ложное плато (Ware 1998 + правило замкнутого контура, Wood 1996). Знак — по окружению:
// isBank=окружение ГЛУБЖЕ уровня (плато — локальная мель/банка); иначе — яма. amp — грубая амплитуда
// |средняя глубина окружения − уровень| (точная — из соундингов внутри петли, следующий шаг 042 C/D).
struct FlatFeature
{
  int face = -1;
  double level = 0.0;
  bool isBank = false;
  double amp = 0.0;
};

// Найти плоские грани и классифицировать банка/яма по средней глубине соседних апексов (детерминирован,
// обход по индексам граней). Через стену/constrained окружение не учитываем (барьер). z сравниваются
// ТОЧНО (целочисленная сетка/уровни контуров), не epsilon.
[[nodiscard]] std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel);

// Цель подъёма банки/ямы (042 C/D, shoal-bias): плоская грань + уровень контура + ЦЕЛЕВАЯ глубина из
// РЕАЛЬНОГО соундинга рядом (мелчайший для банки / глубочайший для ямы). Если соундинга нет — фичу НЕ
// включаем (не выдумываем — IHO S-44 / leadline). amp — |target − level|.
struct BankLift
{
  int face = -1;
  double level = 0.0;
  double target = 0.0;
  bool isBank = false;
};

// Детект банок/ям + цель подъёма из ВИДИМОГО соундинга (отрезок центроид→соундинг не пересекает ни одного
// контурного ребра ⇒ одна монотонная полоса, 059 B4). Среди локальных видимых соундингов цель — SHOAL-BIAS
// экстремум: банка → САМЫЙ МЕЛКИЙ, яма → САМЫЙ ГЛУБОКИЙ (не ближайший, не средний — безопасную мель срезать
// нельзя: Calder & Mayer 2003 / IHO S-44). Видимость — точными предикатами (orient2d). Детерминирован.
[[nodiscard]] std::vector<BankLift> detectBankLifts(const TinField &tin, const Dcel &dcel, const SparseChart &chart);

// «Разумные» вершины изобаты банки/ямы (042 C/D, evidence-anchored): вершины контура УРОВНЯ level,
// ВИДИМЫЕ из плоской грани face (B4 — одна монотонная полоса). Дуга частично-огибающей изобаты вокруг
// банки — вход для формы купола (061). Дедуплицировано, детерминирован.
[[nodiscard]] std::vector<Point> bankFootprint(const TinField &tin, const SparseChart &chart, int face, double level);

// Глубина с куполом банки/ямы в точке q грани lift.face: baseline(P1) + (target−baseline)·27·u·v·w
// (пик в центроиде = target, 0 на рёбрах → углы/рёбра точны, bracket к [target,level] держится).
[[nodiscard]] double bankDomeAt(const TinField &tin, const BankLift &lift, Point q);

// Купол банки над ОБЛАСТЬЮ замкнутой изобаты (061, region-lift): СВЯЗНЫЙ профиль над всем регионом внутри
// петли, а не точечный per-грань пузырь bankDomeAt. amp — амплитуда shoal-bias (level−target для банки,
// >0); target = level − amp (мель). Центр купола — центроид кольца. Профиль радиальный: нормируем луч
// центр→q на расстояние центр→граница вдоль того же луча, t∈[0,1]; высота = amp·(1−t²)² (плоская
// вершина, гладко к 0 на контуре, нулевая производная на t=0 и t=1 → нет складок, 057/055).
struct RegionDome
{
  Point center{0, 0};
  double level = 0.0;
  double amp = 0.0; // >0; пик мельче уровня на amp
};

// Собрать region-купол для петли loop с амплитудой amp (shoal-bias из 042: level−target, >0). center —
// целочисленный центроид кольца. Детерминирован.
[[nodiscard]] RegionDome buildRegionDome(const ContourLoop &loop, double amp);

// Глубина в q под region-куполом: level − amp·(1−t²)², где t — нормированное радиальное расстояние от
// центра к границе петли через q. q ВНЕ петли или amp≤0 → level (плоско, не трогаем). На границе t=1 →
// level точно (bracket держится). q==center → пик level−amp. Видимость кольца и т.п. — фильтры выше.
[[nodiscard]] double regionDomeAt(const RegionDome &dome, const std::vector<Point> &ring, Point q);

} // namespace leadline
