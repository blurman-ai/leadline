#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Powell-Sabin C1 КВАДРАТИЧНЫЙ макроэлемент (6-split): внутренняя точка = центроид, рёбра делятся по
// серединам (совместная конфигурация для type-1 разбиения). Интерполирует вершинные значения
// (tin.depth) и градиенты (vgrad, grid-единицы); C1 поперёк рёбер. Степень 2 (ниже кубики CT) → меньше
// overshoot. Источник (clean-room): Powell & Sabin (1977), ACM TOMS 3(4):316–325, DOI
// 10.1145/355759.355761; конструкция Эрмита по тангенс-плоскостям вершин — стандарт (Lai & Schumaker
// «Spline Functions on Triangulations»). См. GEOMORPHOLOGY_METHODS.md §9.8 / DECISIONS 2026-06-21.
[[nodiscard]] double powellSabinAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                   Point q);

// Аналитический градиент (dz/dx,dz/dy) поверхности PS в q (grid-единицы) — для проверки C1.
[[nodiscard]] std::array<double, 2>
powellSabinGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
