#pragma once

#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "point.h"

namespace leadline
{

// Кандидаты-Steiner для разбивки ЩЕПОК (slivers): середина САМОГО ДЛИННОГО ребра каждой грани с минимальным
// углом < minAngleDeg. Целочисленные, дедуплицированы. Это ПЛАВАЮЩИЕ точки (Z назначается позже из
// геоморфолинии — задача 072); здесь только XY-позиции. НЕ мутирует триангуляцию (детект + размещение).
// Источник: Delaunay refinement (Ruppert 1995, Shewchuk) для устранения skinny-треугольников; отложенная
// геоморфо-высота — ноу-хау (072, прямого источника нет). Детерминирован (обход по индексам граней).
[[nodiscard]] std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg);

// Число граней-щепок (минимальный угол < minAngleDeg). Для замера качества до/после рефайнмента.
[[nodiscard]] int sliverCount(const Triangulation &mesh, double minAngleDeg);

// Разбить КОНТУРНЫЕ (constrained, не-wall) длинные рёбра щепок: вставить узел-середину и заменить constraint
// (u,v) → (u,m),(m,v). На контурном ребре оба конца на ОДНОМ уровне → Z середины = уровень (НЕ floating,
// определён точно). Внутренние рёбра (floating-Z) не трогает — отдельный шаг 072. Возвращает augmented
// CdtInput для повторного delaunayConstrained. Детерминирован. Источник: Ruppert 1995 (split сегментов).
[[nodiscard]] CdtInput refineSliverConstraints(const CdtInput &in, const Triangulation &mesh, double minAngleDeg);

} // namespace leadline
