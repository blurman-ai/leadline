#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// (B) 1D кубический Hermite на ребре — «вставка точки в ребро по сплайну»: значение в параметре
// t∈[0,1] из концов (zi,zj) и касательных (mi,mj = d/dt на концах, обычно g·(Vj−Vi)). Кирпич для (A).
[[nodiscard]] double edgeHermiteZ(double zi, double mi, double zj, double mj, double t);

// (A) Nielson side-vertex C1-интерполянт: радиальный Hermite вершина→противоположная сторона +
// булева сумма трёх операторов. Работает на ЛЮБОМ треугольнике (где Coons-квад неприменим), C1.
// Источник (clean-room): Nielson (1979) J.Approx.Theory 25(4):318–336 (конструкция); веса бленда —
// PLOS One (2020) DOI:10.1371/journal.pone.0231617, ω_i=b_i(1−b_j)(1−b_k)/Σ. vgrad — grid-единицы.
[[nodiscard]] double nielsonAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
