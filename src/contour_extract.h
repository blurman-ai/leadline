#pragma once

#include <vector>

#include "point.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Отрезок изобаты между двумя вершинами на целочисленной сетке.
struct Segment
{
  Point a;
  Point b;
};

// Изобата одного уровня: набор отрезков (marching squares их не сшивает в полилинии).
struct Contour
{
  double level = 0.0;
  std::vector<Segment> segments;
};

// Marching squares по полю truth на уровне level; вершины кроссингов квантизованы на
// целочисленную сетку через quant -> становятся immutable вершинами чарта (sparse-source).
// breakLines — chart break-lines в grid-координатах: если горизонтальное ребро DEM-ячейки режет
// break-line, crossing снапится на неё, чтобы нулевая ширина wall/fault не отступала внутрь ячейки.
std::vector<Segment> extractLevel(const TruthField &field, double level, const Quantizer &quant,
                                  const std::vector<Segment> &breakLines = {});

// Извлечь несколько уровней (sparse-source: напр. {10, 15}).
std::vector<Contour> extractContours(const TruthField &field, const std::vector<double> &levels, const Quantizer &quant,
                                     const std::vector<Segment> &breakLines = {});

} // namespace leadline
