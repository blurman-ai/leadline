#pragma once

#include <optional>

#include "dcel.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Локализовать грань, СОДЕРЖАЩУЮ точку q (координаты сетки), visibility-walk по DCEL на точных
// знаках orient2d, старт с startFace. Возвращает индекс грани или -1 (q вне выпуклой оболочки).
// Walk пересекает любые внутренние рёбра (в т.ч. стены — у них есть twin); локализация чисто
// геометрическая. Исключение зоны стен — на стороне валидации (маска регионов), не здесь.
[[nodiscard]] int locateFace(const Dcel &dcel, Point q, int startFace);

// Барицентрическая P1-глубина в q внутри грани face: z = (Σ detᵢ·zᵢ)/det(face), числители — точные
// __int128, одно double-деление. В исходной вершине возвращает её глубину ТОЧНО (originals-exact).
[[nodiscard]] double baryDepth(const TinField &tin, int face, Point q);

// Локализовать + сэмплировать P1-глубину; nullopt, если q вне оболочки.
[[nodiscard]] std::optional<double> sampleDepth(const TinField &tin, const Dcel &dcel, Point q, int startFace = 0);

} // namespace leadline
