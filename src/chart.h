#pragma once

#include <string>
#include <vector>

#include "contour_extract.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "sounding_sample.h"
#include "truth_field.h"

namespace leadline
{

// Депт-арея: диапазон глубин (min/max) + граничные отрезки (объединение изобат zmin и zmax).
// Заливка/сборка колец отложена (полигонизация — будущая работа, BRIEF §8); для гейта
// Стадии 1 достаточно векторной границы.
struct DeparePolygon
{
  double zmin = 0.0;
  double zmax = 0.0;
  std::vector<Segment> boundary;
};

// Стена/причал как break-line (полилиния на целочисленной сетке).
struct Wall
{
  std::vector<Point> line;
};

// Участок суши (LNDARE из ENC): граничные отрезки колец (exterior + interior-дыры в один список,
// even-odd ray-cast сам исключает дыры). Нужен для маски: над сушей пайплайн НЕ интерполирует глубину.
struct LandArea
{
  std::vector<Segment> boundary;
};

// Разреженный чарт = ВХОД пайплайна (BRIEF §1): контуры, соундинги, DEPARE, стены.
// scale/origin -- параметры квантизации (grid <-> world), чтобы рендер мог вернуться в мир.
struct SparseChart
{
  double scale = 1.0;
  double originX = 0.0;
  double originY = 0.0;
  std::vector<Contour> contours;
  std::vector<Sounding> soundings;
  std::vector<DeparePolygon> depare;
  std::vector<Wall> walls;
  std::vector<LandArea> land;
};

struct ChartBuildOptions
{
  std::vector<double> levels = {10.0, 15.0, 20.0};
  // Шаг упрощённой DEM-сетки для синтетических соундингов: чарт получает не регулярный sample,
  // а картографические экстремумы (ямы/банки/тальвеговые точки), найденные на coarsened field.
  int soundingStep = 24;
  double depareZmin = 10.0;
  double depareZmax = 20.0;
  // Знаменатель целевого масштаба компиляции (напр. 50000 для 1:50k): синтетические контуры
  // marching-squares прореживаются Douglas-Peucker под допуск ~0.3 мм·знаменатель, чтобы лечь в
  // коридор плотности реальных ENC-изобат (задача 086). 0 = без генерализации (совместимость).
  // Применять ТОЛЬКО к синтетике демо; реальные ENC-контуры уже генерализованы.
  double targetScaleDenom = 0.0;
  // Break-lines (стены/коастлайн, grid-координаты), у которых генерализация НЕ упрощает вершины
  // контура — иначе контур вдоль констрейнта схлопывается в длинное ребро → сливер (JOURNEY §59).
  // Каллер заполняет ДО buildSparseChart (стены он строит сам). Пусто = защита выключена.
  std::vector<Segment> protectLines;
  // Break-lines (grid), на которые снапятся crossings marching-squares, если DEM-ячейка режет
  // нулевой-width fault/wall. Это чинит 094: исходный контур у стены должен лежать на стене, а не
  // внутри соседней DEM-ячейки.
  std::vector<Segment> breakLines;
};

DeparePolygon buildDepare(const TruthField &field, double zmin, double zmax, const Quantizer &quant);
Wall buildWall(const SeabedParams &params, const Quantizer &quant);

// Собрать чарт (контуры + соундинги + DEPARE) из ЛЮБОГО truth-поля. Стены добавляет caller
// (аналитическая стена — buildWall; реальные — из ENC), чтобы сборка не зависела от источника.
SparseChart buildSparseChart(const TruthField &field, const Quantizer &quant, const ChartBuildOptions &opts);

// Текстовая сериализация чарта. Координаты целые (точно); double — с precision 17 (round-trip).
void writeChart(const SparseChart &chart, const std::string &path);
SparseChart readChart(const std::string &path);

} // namespace leadline
