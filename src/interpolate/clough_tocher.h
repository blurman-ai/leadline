#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Reduced cubic Clough-Tocher C1-интерполянт (Hsieh-Clough-Tocher 3-split + CTo-построение контрольных
// точек). Истинно C1 поперёк рёбер; интерполирует вершинные значения (tin.depth) и градиенты (vgrad,
// grid-единицы). Источник (clean-room): Kosinka & Cashman (2015), CAGD 37, §3 формулы (11)–(16);
// Speleers (2010); Farin (1985/1986); Clough & Tocher (1965). См. GEOMORPHOLOGY_METHODS.md §9.4/§9.8.
[[nodiscard]] double cloughTocherAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face,
                                    Point q);

// АНАЛИТИЧЕСКИЙ градиент (dz/dx, dz/dy) поверхности CT в точке q грани face (grid-единицы). Истинный
// градиент кубики — без конечной разности (которая у изогнутого патча мешает кривизну с изломом на
// ребре). Для проверки C1: градиент должен совпадать поперёк ребра с обеих граней.
[[nodiscard]] std::array<double, 2>
cloughTocherGradAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

// [min,max] всех BB-контрольных ординат CT-элемента грани (выпуклая оболочка Безье): если он внутри
// [min,max] угловых глубин — поверхность ГАРАНТИРОВАННО не звенит. Для anti-overshoot натяжения.
[[nodiscard]] std::array<double, 2> cloughTocherControlSpan(const TinField &tin,
                                                            const std::vector<std::array<double, 2>> &vgrad, int face);

} // namespace leadline
