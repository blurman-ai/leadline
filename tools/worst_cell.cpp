// WORST-CELL PROBE (#125): partition the truth field into cellsX*cellsY cells; in each cell find
// the truth-grid node where naive (P1) is MAXIMALLY wrong, then report every estimator's value at
// that node. Answers what a whole-field mean cannot: at the point where naive is worst in each
// region, does geomorph recover it? Logic C++, deterministic; no plotting.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

void printGrid(const std::vector<CellWorst> &cells, int cellsX, int cellsY)
{
  std::printf("=== absNaiveErr (m), row 0 = south ===\n");
  for (int row = cellsY - 1; row >= 0; --row)
  {
    for (int col = 0; col < cellsX; ++col)
    {
      std::printf("%6.2f", cells[static_cast<std::size_t>(row) * cellsX + col].absNaiveErr);
    }
    std::printf("\n");
  }
}

void printDetail(const std::vector<CellWorst> &cells)
{
  std::vector<const CellWorst *> sorted;
  for (const CellWorst &c : cells)
  {
    sorted.push_back(&c);
  }
  std::sort(sorted.begin(), sorted.end(),
            [](const CellWorst *a, const CellWorst *b) { return a->absNaiveErr > b->absNaiveErr; });

  std::printf("\n=== per-cell worst node (sorted by absNaiveErr desc) ===\n");
  for (const CellWorst *c : sorted)
  {
    if (c->n == 0)
    {
      std::printf("cell(%d,%d) n=0 (all outside hull)\n", c->col, c->row);
      continue;
    }
    std::printf("cell(%d,%d) worst@(%.0f,%.0f) n=%4d | truth %6.2f | naive %+6.2f | geo %+6.2f | hss %+6.2f | "
                "case1 %+6.2f\n",
                c->col, c->row, c->x, c->y, c->n, c->truth, c->naive - c->truth, c->geo - c->truth, c->hss - c->truth,
                c->case1 - c->truth);
  }
}

void printSummary(const std::vector<CellWorst> &cells)
{
  int populated = 0;
  int geoBeatsNaive = 0;
  double sumAbsNaiveErr = 0.0;
  double maxAbsNaiveErr = 0.0;
  int maxCol = 0, maxRow = 0;
  for (const CellWorst &c : cells)
  {
    if (c.n == 0)
    {
      continue;
    }
    ++populated;
    sumAbsNaiveErr += c.absNaiveErr;
    if (c.absNaiveErr > maxAbsNaiveErr)
    {
      maxAbsNaiveErr = c.absNaiveErr;
      maxCol = c.col;
      maxRow = c.row;
    }
    if (std::fabs(c.geo - c.truth) < std::fabs(c.naive - c.truth))
    {
      ++geoBeatsNaive;
    }
  }
  const double meanAbsNaiveErr = populated > 0 ? sumAbsNaiveErr / populated : 0.0;
  std::printf("\ncells where geo beats naive at the worst node: %d/%d | mean absNaiveErr over cells %.3f | "
              "max absNaiveErr %.2f @cell(%d,%d)\n",
              geoBeatsNaive, populated, meanAbsNaiveErr, maxAbsNaiveErr, maxCol, maxRow);
}

} // namespace

int main(int argc, char **argv)
{
  const std::string scene = argc > 1 ? argv[1] : "v2";
  const int cellsX = argc > 2 ? std::atoi(argv[2]) : 5;
  const int cellsY = argc > 3 ? std::atoi(argv[3]) : 5;

  const LabScene sc = buildLabScene(scene);
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};

  const std::vector<CellWorst> cells = worstVsNaivePerCell(env, cellsX, cellsY);

  std::printf("=== worst_cell: scene=%s cells=%dx%d ===\n", scene.c_str(), cellsX, cellsY);
  printGrid(cells, cellsX, cellsY);
  printDetail(cells);
  printSummary(cells);
  return 0;
}
