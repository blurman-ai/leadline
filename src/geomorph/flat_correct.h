#pragma once

#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Плоская грань = три вершины с РАВНОЙ глубиной (один контур / один уровень). Сравнение целое
// по depth-индексам (НЕ epsilon). Такая грань не несёт сечения — рисует ложную террасу/плато и
// тупик стока (Ware 1998). depth выровнен с tin.ct.mesh.vertices по индексам.
[[nodiscard]] bool isFlatFace(const TinField &tin, int face);

// Число плоских граней в TIN. Для замера до/после коррекции.
[[nodiscard]] int flatFaceCount(const TinField &tin);

// Результат коррекции: исправленный TIN + сводка. Вершины (оригиналы) НЕ двигаются — меняется
// только диагональ пары граней (топология), depth по индексам тот же.
struct FlatCorrectResult
{
  TinField tin;
  int flatBefore = 0;
  int flatAfter = 0;
  int flips = 0; // сколько диагоналей перевёрнуто
};

// Коррекция плоских граней edge-swap по Ware 1998 (формула, не код). Для каждой плоской грани,
// делящей СВОБОДНОЕ (не constrained, не wall) ребро с НЕ-плоским соседом, переворачиваем общую
// диагональ четырёхугольника, ЕСЛИ swap: (1) геометрически валиден — четырёхугольник строго
// выпуклый (точный orient2d, predicates.h); (2) убирает плоскую грань — обе новые грани не плоские.
// Критерий swap — НЕ Делоне: CDT уже Делоне-валиден, поэтому Делоне-flip (inCircle) не сработал бы
// ни разу; Ware осознанно отступает от Делоне (data-dependent triangulation), чтобы убрать ложную
// террасу. Constrained/wall-рёбра immutable — НЕ флипаются. Замкнутые плоские «карманы» (нет
// свободного ребра к другому уровню) НЕ трогаем — это §9/задача 040 (Steiner), здесь честный
// остаток. Детерминирован: обход по индексам граней/полурёбер, фикс tie-break (меньший индекс).
[[nodiscard]] FlatCorrectResult correctFlatFaces(const TinField &tin);

} // namespace leadline
