#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Сторона-зависимая глубина узла стены (vertical fault, 054). Стена держит глубину вплотную и рвёт
// её поперёк: водная (глубокая) сторона и тыл (мелкая) несут РАЗНЫЕ z. resolved=false -> у одной из
// сторон нет не-стенных данных, фолбэк на одно-z (= наив). Источник стороны — геометрия/глубины
// чарта (глубже = вода), не эвристика (DECISIONS «054 vertical fault»).
struct WallSideDepth
{
  int node = -1;
  double water = 0.0; // глубокая сторона
  double back = 0.0;  // мелкая сторона
  bool resolved = false;
};

// Для каждого узла стены разнести не-стенных соседей 1-кольца на две стороны стены (знак точного
// orient2d относительно wall-ребра) и взять ближайшую глубину с каждой стороны; глубже = water.
// TIN не меняется (originals-exact). Детерминировано (ties -> меньший индекс).
[[nodiscard]] std::vector<WallSideDepth> wallSideDepths(const Dcel &dcel, const TinField &tin);

} // namespace leadline
