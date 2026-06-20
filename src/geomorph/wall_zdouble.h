#pragma once

#include <vector>

#include "dcel.h"
#include "point.h"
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

// Node-indexed сторона-зависимое поле глубин стены для оценки (054 шаг 2). ref[v]>=0 -> узел стены с
// двумя сторонами; posZ/negZ — глубина ближайшего не-стенного соседа на стороне orient2d>0 / <0.
// ref[v]==-1 у не-стенных и нерешённых узлов (там оценка падает на наив).
struct WallField
{
  std::vector<int> ref;
  std::vector<double> posZ;
  std::vector<double> negZ;
};

[[nodiscard]] WallField buildWallField(const Dcel &dcel, const TinField &tin);

// Сторона-зависимая P1-глубина в грани face в точке q: у углов-стены z подставляется по геом. стороне
// грани (posZ/negZ относительно линии узел->ref), не-стенные/нерешённые — tin.depth. Поверхность
// держит глубину до стены и рвётся поперёк; не течёт через стену; bracket в пределах подставленных
// угловых z (P1 — выпуклая комбинация); настоящие соундинги originals-exact.
[[nodiscard]] double wallBaryDepth(const TinField &tin, const WallField &wf, int face, Point q);

} // namespace leadline
