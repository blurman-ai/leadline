#pragma once

#include <optional>
#include <utility>

#include "geomorph/wall_zdouble.h"
#include "stage4.h"

namespace leadline
{

// Само-диагностика качества поверхности (055): тонкие «иглы» и ИЗЛОМЫ по рёбрам. Излом geomorph-
// поверхности на НЕ-исходном (свободном) ребре — артефакт per-face добавки (морщина); на
// constrained/wall ребре — законный разрыв (стена/контур). Наив (P1) C0 → его изломов быть НЕ должно
// (контроль). Цель будущего фикса (по-вершинное смешивание / флип): geomorphBadFolds -> 0.
struct SurfaceDiag
{
  int faces = 0;
  int slivers = 0;          // треугольники с минимальным углом < порога
  int interiorEdges = 0;    // внутренние рёбра (с twin)
  int geomorphBadFolds = 0; // скачок geomorph > eps на свободном ребре — АРТЕФАКТ
  int geomorphOkFolds = 0;  // скачок geomorph на constrained/wall ребре — законно
  int wallFaultFolds = 0; // из них именно на WALL-ребре (причал): сторона-зависимый z-разрыв (054)
  double worstWallJump = 0.0; // м, макс z-разрыв поперёк wall-ребра — «высота стенки»
  int naiveBadFolds = 0;      // контроль: наив C0 → ожидаем 0
  double worstGeomorphBadFold = 0.0; // м, макс скачок на свободном ребре
  // C1-линейка (гладкость наклона): двугранный угол между реконструированной поверхностью двух
  // граней на СВОБОДНОМ ребре, градусы. *Folds меряют только C0 (ступеньку высоты); этот угол —
  // ВИДИМЫЙ излом наклона. Наив P1 — фасетный baseline (НЕ ноль: P1 это C0, не C1). Истинный C1
  // (Clough-Tocher) обязан опустить geomorph-mean к малому, не тронув изломы на стене/контуре.
  double geomorphFreeDihedralMeanDeg = 0.0;
  double geomorphFreeDihedralWorstDeg = 0.0;
  double naiveFreeDihedralMeanDeg = 0.0; // фасетный baseline для сравнения
};

// minAngle — порог «иглы» (градусы); foldEps — порог излома (м). Детерминирована.
[[nodiscard]] SurfaceDiag surfaceDiagnostics(const Stage4Mesh &mesh, const WallField &wf, double minAngle,
                                             double foldEps);

// Двугранный угол {geomorph°, naive°} на ВНУТРЕННЕМ ребре h (односторонние градиенты у середины ребра,
// probe-треугольник вдвинут внутрь грани). nullopt на игле/вырождении (конечная разность недостоверна).
// minAngle — порог иглы (град); масштаб берётся из mesh.quant. Per-edge сырьё для пробы #103. Детерминирована.
[[nodiscard]] std::optional<std::pair<double, double>> edgeDihedral(const Stage4Mesh &mesh, const WallField &wf, int h,
                                                                    double minAngle);

} // namespace leadline
