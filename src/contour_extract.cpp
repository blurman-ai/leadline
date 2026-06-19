#include "contour_extract.h"

#include <array>

namespace leadline
{

namespace
{

// Углы ячейки: 0=(i,j), 1=(i+1,j), 2=(i+1,j+1), 3=(i,j+1). Ребро e соединяет углы e и (e+1)%4.
struct Cell
{
  std::array<double, 4> cx;
  std::array<double, 4> cy;
  std::array<double, 4> cv;
};

// Таблица marching squares: для каждого из 16 случаев до двух пар рёбер (e0,e1)(e2,e3),
// -1 = нет отрезка. Сёдла (5, 10) разрешены фиксированно (мелкий артефакт на седле — ок для гейта).
constexpr std::array<std::array<int, 4>, 16> kEdgeTable = {{
    {{-1, -1, -1, -1}},
    {{3, 0, -1, -1}},
    {{0, 1, -1, -1}},
    {{3, 1, -1, -1}},
    {{1, 2, -1, -1}},
    {{3, 0, 1, 2}},
    {{0, 2, -1, -1}},
    {{3, 2, -1, -1}},
    {{2, 3, -1, -1}},
    {{2, 0, -1, -1}},
    {{0, 1, 2, 3}},
    {{2, 1, -1, -1}},
    {{1, 3, -1, -1}},
    {{1, 0, -1, -1}},
    {{0, 3, -1, -1}},
    {{-1, -1, -1, -1}},
}};

Point crossing(const Cell &c, int edge, double level, const Quantizer &quant)
{
  const auto a = static_cast<std::size_t>(edge);
  const auto b = static_cast<std::size_t>((edge + 1) % 4);
  const double denom = c.cv[b] - c.cv[a];
  const double t = (denom != 0.0) ? (level - c.cv[a]) / denom : 0.0;
  return quant.toGrid(c.cx[a] + t * (c.cx[b] - c.cx[a]), c.cy[a] + t * (c.cy[b] - c.cy[a]));
}

int caseIndex(const Cell &c, double level)
{
  int idx = 0;
  for (std::size_t k = 0; k < 4; ++k)
  {
    if (c.cv[k] >= level)
    {
      idx |= (1 << k);
    }
  }
  return idx;
}

void marchCell(const Cell &c, double level, const Quantizer &quant, std::vector<Segment> &out)
{
  const std::array<int, 4> &row = kEdgeTable[static_cast<std::size_t>(caseIndex(c, level))];
  for (std::size_t k = 0; k < 4; k += 2)
  {
    if (row[k] < 0)
    {
      continue;
    }
    out.push_back(Segment{crossing(c, row[k], level, quant), crossing(c, row[k + 1], level, quant)});
  }
}

Cell cellAt(const TruthField &field, int i, int j)
{
  return Cell{
      {{field.worldX(i), field.worldX(i + 1), field.worldX(i + 1), field.worldX(i)}},
      {{field.worldY(j), field.worldY(j), field.worldY(j + 1), field.worldY(j + 1)}},
      {{field.at(i, j), field.at(i + 1, j), field.at(i + 1, j + 1), field.at(i, j + 1)}},
  };
}

} // namespace

std::vector<Segment> extractLevel(const TruthField &field, double level, const Quantizer &quant)
{
  std::vector<Segment> segments;
  for (int j = 0; j + 1 < field.ny(); ++j)
  {
    for (int i = 0; i + 1 < field.nx(); ++i)
    {
      marchCell(cellAt(field, i, j), level, quant, segments);
    }
  }
  return segments;
}

std::vector<Contour> extractContours(const TruthField &field, const std::vector<double> &levels, const Quantizer &quant)
{
  std::vector<Contour> contours;
  contours.reserve(levels.size());
  for (double level : levels)
  {
    contours.push_back(Contour{level, extractLevel(field, level, quant)});
  }
  return contours;
}

} // namespace leadline
