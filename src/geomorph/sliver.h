#pragma once

#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "point.h"

namespace leadline
{

// Кандидаты-Steiner для разбивки ЩЕПОК (slivers): середина САМОГО ДЛИННОГО ребра каждой грани с минимальным
// углом < minAngleDeg. Целочисленные, дедуплицированы. Это ПЛАВАЮЩИЕ точки (Z назначается позже из
// геоморфолинии — задача 072); здесь только XY-позиции. НЕ мутирует триангуляцию (детект + размещение).
// Источник: Delaunay refinement (Ruppert 1995, Shewchuk) для устранения skinny-треугольников; отложенная
// геоморфо-высота — ноу-хау (072, прямого источника нет). Детерминирован (обход по индексам граней).
[[nodiscard]] std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg);

// Число граней-щепок (минимальный угол < minAngleDeg). Для замера качества до/после рефайнмента.
[[nodiscard]] int sliverCount(const Triangulation &mesh, double minAngleDeg);

// Разбить КОНТУРНЫЕ (constrained, не-wall) длинные рёбра щепок: вставить узел-середину и заменить constraint
// (u,v) → (u,m),(m,v). На контурном ребре оба конца на ОДНОМ уровне → Z середины = уровень (НЕ floating,
// определён точно). Внутренние рёбра (floating-Z) не трогает — отдельный шаг 072. Возвращает augmented
// CdtInput для повторного delaunayConstrained. Детерминирован. Источник: Ruppert 1995 (split сегментов).
[[nodiscard]] CdtInput refineSliverConstraints(const CdtInput &in, const Triangulation &mesh, double minAngleDeg);

// Случай 2 (ОПРОВЕРГНУТО на реальных данных, JOURNEY 41): вставка midpoint ВНУТРЕННИХ длинных рёбер щепок
// УХУДШАЕТ — щепок 794→1069 (новая точка плодит новые тонкие грани). Edge-midpoint — НЕ то место Steiner;
// литература (Ruppert) требует CIRCUMCENTER, но он — сконструированная точка ВНЕ грида (запрещено v1:
// no constructed points / snap-rounding). Оставлено как ИЗМЕРЕННЫЙ ТУПИК (тест документирует), НЕ для
// продакшена. Удаление внутренних щепок в v1 заблокировано → пока обходим в метриках.
[[nodiscard]] CdtInput refineSliversInterior(const CdtInput &in, const Triangulation &mesh, double minAngleDeg);

// Идея автора (GRID-SAFE, без Шевчука): группа щепок-«ФЭН» вокруг ОДНОЙ вершины — это ФАТ-регион (в отличие
// от одной тонкой щепки), в нём ЕСТЬ внутренние целые точки. Вставляем ОДНУ целую точку в СЕРЕДИНУ веера
// (центроид его вершин), Делоне перестраивается вокруг неё. minSliverTris — мин. число щепок на вершине,
// чтобы считать фэном (≈ порог угла, подбирается). kMargin — барицентрический отступ от КОНСТРЕЙНД-ребра
// (>0, инвариант: не подходить близко к фикс. рёбрам). Z — заглушка (среднее глубин), из геоморфолинии позже.
[[nodiscard]] CdtInput refineSliverFans(const CdtInput &in, const Triangulation &mesh, double minAngleDeg,
                                        int minSliverTris, double kMargin = 0.15);

// Итеративный фэн-рефайнмент: повторяет {refineSliverFans → перестроить CDT} до maxPasses проходов или до
// фикс-точки (новых точек не вставлено). Каждый проход видит НОВЫЕ веера, возникшие после ретриангуляции —
// одного прохода мало (реальное дно щепок не имеет). Перестраивает CDT внутри. Детерминирован, grid-safe.
// Дефолты подобраны свипом (tools/sliver_probe): k=3 — ЕДИНСТВЕННЫЙ сходящийся (k=2 расходится: щепки
// плодятся без фикс-точки), margin=0.05 — лучший сходящийся (794→406, −49% на аналитике). Пол ≈400 —
// щепки, прижатые к КОНСТРЕЙНД-рёбрам (77% остатка): margin их трогать запрещает (мотивирует v2-circumcenter).
[[nodiscard]] CdtInput refineSliverFansIter(const CdtInput &in, double minAngleDeg, int minSliverTris = 3,
                                            double kMargin = 0.05, int maxPasses = 12);

} // namespace leadline
