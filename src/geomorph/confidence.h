#pragma once

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Поле доверия (§0.5): высоко у данных, низко в широких разрывах между редкими ограничениями.
// C(q)=exp(−(d/dRef)²) ∈ (0,1], где d — расстояние до ближайшей вершины грани (≈ ближайшего
// оригинала чарта), dRef — характерный масштаб сетки. У ограничения (d=0) C=1. Сэмплируется тем
// же point-location, что и поверхность; питает визуализацию неопределённости и routing (Стадия 5).
// Источник: Amante-Eakins 2016 (неопределённость растёт с удалением от данных); форма —
// калиброванная композиция (DECISIONS, стоп-флаг 031).

// Характерный масштаб сетки = средняя длина ребра грани (для нормировки расстояния).
[[nodiscard]] double referenceScale(const TinField &tin);

// Доверие в точке q внутри грани face.
[[nodiscard]] double confidenceAt(const TinField &tin, int face, Point q, double dRef);

} // namespace leadline
