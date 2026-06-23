#pragma once

#include <cstdint>
#include <vector>

#include "contour_extract.h"

namespace leadline
{

// Генерализация изобаты под масштаб карты: сшить неупорядоченные отрезки marching-squares в
// полилинии, упростить Douglas-Peucker (1973) с допуском epsilonGrid (в единицах сетки), вернуть
// отрезки. ВАЖНО (clean-room, originals-exact): DP оставляет ПОДМНОЖЕСТВО исходных вершин —
// ни сдвига, ни новых точек; целые вершины остаются целыми. Перпендикуляр считается точно в
// __int128 (cross^2 vs eps^2*len^2), без floating-point предиката.
// epsilonGrid <= 0 -> контур без изменений (обратная совместимость).
// breakLines/protectMargin: вершины контура в пределах protectMargin (units сетки) от любого
// break-line отрезка НЕ упрощаются (остаются якорями DP). Иначе контур вдоль стены/коастлайна
// схлопывается в длинное ребро и CDT строит сливер у констрейнта (JOURNEY §59). protectMargin<=0
// или пустой breakLines -> защита выключена.
// Источники: Douglas & Peucker 1973; IHO S-4 / S-57 генерализация изобат (GLOSSARY).
Contour generalizeContour(const Contour &contour, std::int64_t epsilonGrid, const std::vector<Segment> &breakLines = {},
                          std::int64_t protectMargin = 0);

} // namespace leadline
