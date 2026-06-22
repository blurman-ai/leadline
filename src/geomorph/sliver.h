#pragma once

#include <vector>

#include "cdt.h"
#include "point.h"

namespace leadline
{

// Кандидаты-Steiner для разбивки ЩЕПОК (slivers): середина САМОГО ДЛИННОГО ребра каждой грани с минимальным
// углом < minAngleDeg. Целочисленные, дедуплицированы. Это ПЛАВАЮЩИЕ точки (Z назначается позже из
// геоморфолинии — задача 072); здесь только XY-позиции. НЕ мутирует триангуляцию (детект + размещение).
// Источник: Delaunay refinement (Ruppert 1995, Shewchuk) для устранения skinny-треугольников; отложенная
// геоморфо-высота — ноу-хау (072, прямого источника нет). Детерминирован (обход по индексам граней).
[[nodiscard]] std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg);

} // namespace leadline
