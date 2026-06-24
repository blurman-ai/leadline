#pragma once

#include <array>
#include <vector>

#include "debug/probe.h"
#include "stage4.h"
#include "truth_field.h"

namespace leadline
{

// Вершина display-меша (мировые координаты). z_naive и z_geomorph СОВПАДАЮТ в исходных узлах
// (CONSISTENCY) и расходятся в интерьере граней — поэтому меш рефайнут, иначе тумблер «мёртвый».
// zThal — ОТДЕЛЬНЫЙ слой «тальвег»: наив + прогиб к deep-якорю (наив неприкосновенен, фича = свой слой).
struct ViewerVertex
{
  double x;
  double y;
  double zNaive;
  double zGeo;
  double zThal;
  double conf;
};

// Ребро базовой CDT для скелет-оверлея: индексы в tinNodes, type 0=normal/1=constrained/2=wall.
struct ViewerEdge
{
  int a;
  int b;
  int type;
};

// Отрезок изобаты-источника (мировые координаты) с уровнем — для слоя sparse.
struct ViewerSeg
{
  double ax;
  double ay;
  double bx;
  double by;
  double level;
};

struct ViewerSounding
{
  double x;
  double y;
  double depth;
  bool support = false; // true = neatline-опора триангуляции (отдельный слой), не картографическая отметка (095)
};

using ViewerPt = std::array<double, 2>;

// Display-ready данные вьювера (passive data carrier, всё в мировых координатах). Только
// визуализация: сериализуется в VTK (050) и JSON (051), геометрию не реконструирует.
struct ViewerData
{
  std::vector<ViewerVertex> surface;    // вершины рефайнутого меша
  std::vector<std::array<int, 3>> tris; // треугольники (индексы в surface)
  std::vector<double> triSlopeDeg;  // наклон базовой грани (град), параллельно tris
  std::vector<double> triAspectDeg; // compass-экспозиция базовой грани [0,360); -1=flat
  std::vector<ViewerPt> tinNodes;   // узлы базовой CDT (мир)
  std::vector<double> tinNodeZ;     // глубина узла CDT (= z_naive == z_geomorph там)
  std::vector<ViewerEdge> edges;    // рёбра базовой CDT с типом
  std::vector<ViewerSeg> contours;  // изобаты-источники
  std::vector<ViewerSounding> soundings;    // соундинги-источники
  std::vector<std::vector<ViewerPt>> walls; // стены как полилинии
  GridSpec truthSpec;                       // даунсемпленная сетка truth
  std::vector<double> truthZ;               // row-major (j внешний, i внутренний)
  std::array<double, 6> bbox;               // xmin,xmax,ymin,ymax,zmin,zmax
};

// Опции сборки display-данных (редкие — в struct, не в позиционные аргументы):
struct ViewerOptions
{
  int refine = 4;                          // k×k разбиение каждой грани (k>=1)
  int truthStride = 2;                     // прореживание truth-сетки (>=1)
  std::string surfaceName = "поверхность"; // подпись слоя поверхности
  bool fullScene = true; // (устар.) не влияет на содержимое — база всегда наив+контуры+дем
};

// Собрать display-данные из Stage4Mesh. Детерминировано. probe (085): пайплайн рисует ЧЕРЕЗ probe ВСЮ сцену
// (поверхность + карта + отладка геоморфа) — дефолт NullProbe -> вывод байт-идентичен. ViewerData всё ещё
// возвращается (для vtk/golden).
// БАЗА: исходный дем (сетка) + контуры + наив (на исходной сетке). Без апскейла. Детерминировано.
[[nodiscard]] ViewerData buildViewerData(const Stage4Mesh &mesh, const TruthField &truth,
                                         const ViewerOptions &opts = {}, Probe &probe = nullProbe());

// ФАЗА АПСКЕЙЛА (опциональна): геоморф/тальвег поверхности (на сгущённой сетке) + соундинги/стены/рёбра +
// ориентиры. Не вызвал — её нет, база работает сама. Эмитит в probe (SceneProbe); NullProbe -> no-op.
void emitUpscaleScene(const Stage4Mesh &mesh, const TruthField &truth, Probe &probe);

} // namespace leadline
