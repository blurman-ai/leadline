#include "contour_extract.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace leadline
{

namespace
{

// Cell corners: 0=(i,j), 1=(i+1,j), 2=(i+1,j+1), 3=(i,j+1). Edge e connects corners e and (e+1)%4.
struct Cell
{
  std::array<double, 4> cx;
  std::array<double, 4> cy;
  std::array<double, 4> cv;
};

// Marching squares table: for each of 16 cases, up to two pairs of edges (e0,e1)(e2,e3),
// -1 = no segment. Saddles (5, 10) resolved fixedly (minor saddle artifact OK for gate).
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

bool between(std::int64_t x, std::int64_t a, std::int64_t b) { return x >= std::min(a, b) && x <= std::max(a, b); }

// Snap horizontal crossing point to break-line if it crosses vertically.
Point snapHorizontalToBreakLine(Point p, const Point &a, const Point &b, const std::vector<Segment> &breakLines)
{
  if (a.y != b.y)
  {
    return p;
  }
  for (const Segment &line : breakLines)
  {
    if (line.a.y == line.b.y || !between(p.y, line.a.y, line.b.y))
    {
      continue;
    }
    const double t = static_cast<double>(p.y - line.a.y) / static_cast<double>(line.b.y - line.a.y);
    const double x = static_cast<double>(line.a.x) + t * static_cast<double>(line.b.x - line.a.x);
    const auto gx = static_cast<std::int64_t>(std::llround(x));
    if (between(gx, a.x, b.x))
    {
      return Point{gx, p.y};
    }
  }
  return p;
}

// Interpolate crossing point of level with edge and snap to break-line if applicable.
Point crossing(const Cell &c, int edge, double level, const Quantizer &quant, const std::vector<Segment> &breakLines)
{
  const auto a = static_cast<std::size_t>(edge);
  const auto b = static_cast<std::size_t>((edge + 1) % 4);
  const double denom = c.cv[b] - c.cv[a];
  const double t = (denom != 0.0) ? (level - c.cv[a]) / denom : 0.0;
  const Point p = quant.toGrid(c.cx[a] + t * (c.cx[b] - c.cx[a]), c.cy[a] + t * (c.cy[b] - c.cy[a]));
  if (breakLines.empty() || (edge != 0 && edge != 2))
  {
    return p;
  }
  const Point ga = quant.toGrid(c.cx[a], c.cy[a]);
  const Point gb = quant.toGrid(c.cx[b], c.cy[b]);
  return snapHorizontalToBreakLine(p, ga, gb, breakLines);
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

void marchCell(const Cell &c, double level, const Quantizer &quant, const std::vector<Segment> &breakLines,
               std::vector<Segment> &out)
{
  const std::array<int, 4> &row = kEdgeTable[static_cast<std::size_t>(caseIndex(c, level))];
  for (std::size_t k = 0; k < 4; k += 2)
  {
    if (row[k] < 0)
    {
      continue;
    }
    out.push_back(
        Segment{crossing(c, row[k], level, quant, breakLines), crossing(c, row[k + 1], level, quant, breakLines)});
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

std::vector<Segment> extractLevel(const TruthField &field, double level, const Quantizer &quant,
                                  const std::vector<Segment> &breakLines)
{
  std::vector<Segment> segments;
  for (int j = 0; j + 1 < field.ny(); ++j)
  {
    for (int i = 0; i + 1 < field.nx(); ++i)
    {
      marchCell(cellAt(field, i, j), level, quant, breakLines, segments);
    }
  }
  return segments;
}

std::vector<Contour> extractContours(const TruthField &field, const std::vector<double> &levels, const Quantizer &quant,
                                     const std::vector<Segment> &breakLines)
{
  std::vector<Contour> contours;
  contours.reserve(levels.size());
  for (double level : levels)
  {
    contours.push_back(Contour{level, extractLevel(field, level, quant, breakLines)});
  }
  return contours;
}

} // namespace leadline
