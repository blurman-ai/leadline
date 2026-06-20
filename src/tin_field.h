#pragma once

#include <array>
#include <vector>

#include "cdt.h"

namespace leadline
{

// Depth-bearing TIN: constrained-триангуляция + глубина на каждую вершину (выровнена по
// индексам с ct.mesh.vertices). Поверхность глубины P1-линейная на гранях (Стадия 3);
// геоморфология Стадии 4 будет работать поверх этого же объекта.
struct TinField
{
  ConstrainedTriangulation ct;
  std::vector<double> depth;
};

// Собрать TinField; глубина обязана быть выровнена с вершинами (assert size).
TinField buildTinField(ConstrainedTriangulation ct, std::vector<double> depth);

// Три угловые глубины грани face в порядке вершин треугольника (a, b, c).
[[nodiscard]] std::array<double, 3> faceDepths(const TinField &tin, int face);

// Средняя длина трёх рёбер грани face (grid-единицы) — локальный масштаб TIN для ядер/зондов.
[[nodiscard]] double faceMeanEdge(const TinField &tin, int face);

} // namespace leadline
