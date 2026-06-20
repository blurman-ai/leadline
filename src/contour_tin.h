#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// Отрезок изобаты: концы — координаты СЕТКИ в double (выходная геометрия, НЕ вершина TIN и НЕ
// садится на целочисленную сетку). face — индекс грани-источника (для bracket-инварианта).
struct IsoSeg
{
  double ax;
  double ay;
  double bx;
  double by;
  int face;
};

// Изобата одного уровня: несшитые отрезки (контракт как у contour_extract — без сшивки в v1).
struct IsoLevel
{
  double level;
  std::vector<IsoSeg> segs;
};

// Face-marching по TIN: на каждой грани уровень пересекает ровно 2 straddling-ребра -> один
// отрезок (P1-линейная глубина). Стены — барьеры по построению (срез пофайсовый). См. DECISIONS.
IsoLevel contourLevel(const TinField &tin, double level);
std::vector<IsoLevel> contourLevels(const TinField &tin, const std::vector<double> &levels);

} // namespace leadline
