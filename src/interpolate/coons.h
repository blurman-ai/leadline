#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Bilinearly-blended Coons patch на треугольной грани (трансфинитный, ИНТЕРПОЛИРУЮЩИЙ границу).
// Класс отличный от радиального Nielson side-vertex: граница каждой стороны — кубический Эрмит по
// её концам и касательным (vgrad·ребро), а три стороны сшиваются булевой суммой Кунса
// P = P_a ⊕ P_b ⊕ P_c (projector-сумма), с барицентрическими бленд-функциями. На аффинных данных
// сводится к плоскости (линейно-точен == P1). Источник (clean-room): Coons (1967) MAC-TR-41 (булева
// сумма / трансфинит); Farin (2002) Curves and Surfaces for CAGD, 5th ed. (bilinearly-blended Coons);
// треугольная адаптация бленда — PLOS One (2020) DOI:10.1371/journal.pone.0231617. vgrad — grid-единицы.
[[nodiscard]] double coonsAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
