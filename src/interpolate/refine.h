#pragma once

#include <vector>

#include "cdt_input.h"
#include "insert_sink.h"
#include "tin_field.h"

namespace leadline
{

// Сгущение TIN между charted-контурами вставкой Steiner-вершин (задача 040, мост Стадии 3→4).
//
// Steiner-точка ставится в ЦЕНТРОИД грани-кандидата — строго внутри (положительный знак точного
// orient2d по 3 рёбрам CCW, ни один не ноль; никаких построенных пересечений, никакого снэпа сверх
// ≤1 клетки v2-relax). Высота — линейная барицентрика по СОДЕРЖАЩЕЙ грани (sample.h baryDepth,
// §9.2/9.3 досье: Farin/Möbius): z — выпуклая комбинация угловых глубин → структурно лежит в bracket
// [min,max] грани. Оригиналы immutable: координата и глубина переносятся в пересборку без изменения
// (ZERO deviation). Затем TIN пересобирается delaunayConstrained (публичный API, ядро не трогаем).
//
// Критерий вставки — reference-заглушка (needs-citation в 040): грань-кандидат КРУПНАЯ (mean-edge >
// maxMeanEdge — между контурами данных мало). Дробление крупной грани между РАЗНЫМИ уровнями даёт
// центроиду промежуточную глубину и снимает часть ложных террас вокруг.
//
// ВАЖНО (находка 040, проверено на реальном чарте): refineFlat НЕ убирает плоские «карманы». Центроид
// ПЛОСКОЙ грани наследует ту же равную глубину (выпуклая комбинация равных = та же) → новые грани снова
// плоские, их число РАСТЁТ. Чисто-плоский карман одного уровня не несёт градиента — геометрией его не
// разбить; его «добивает» интерполяция глубины Стадии 4 (aniso/coons), а не вставка вершин. Поэтому
// refineFlat=false по умолчанию; флаг оставлен для диагностики/гейта (показать рост плоских граней).
// Error-driven / Rivara / Ruppert — отдельной под-задачей после закрытия публичной цитатой.
// Детерминизм: грани обходятся по индексу, центроид целочислен, дедуп по координате узла.

struct RefineParams
{
  // Порог «крупной» грани: средняя длина ребра грани (grid-единицы) больше → кандидат.
  double maxMeanEdge = 60000.0; // 0 → крупные грани не уплотняем
  bool refineFlat = false; // диагностика: уплотнять плоские грани (см. находку выше — НЕ помогает)
  int maxIterations = 1;   // проходов вставки (каждый пересобирает TIN)
};

struct RefineStats
{
  int flatBefore = 0; // плоских граней до уплотнения (flatFaceCount)
  int flatAfter = 0;  // плоских граней после
  int inserted = 0;   // вставлено Steiner-вершин
  int rejected = 0; // отвергнуто (центроид не строго внутри / дубликат узла)
  int bracketViolations = 0; // z Steiner-вершины вне bracket содержащей грани (цель: 0)
  int iterations = 0;        // фактически выполнено проходов
};

// Пересобранный TIN с добавленными Steiner-узлами (оригиналы immutable, constraints те же).
struct RefineResult
{
  TinField tin;   // уплотнённый TIN
  CdtInput input; // вход с добавленными Steiner-узлами (для следующих стадий)
  RefineStats stats;
};

// Уплотнить TIN. in.nodes/in.depth должны быть выровнены с tin по индексам (как из cdtInputFromChart
// → delaunayConstrained → buildTinField). Возвращает пересобранный TIN. Детерминирован.
[[nodiscard]] RefineResult refine(const TinField &tin, const CdtInput &in, const RefineParams &params);

// Хук-вариант (085): вычисление Steiner-точек отделено от вставки — каждая вершина идёт через sink
// (он решает: только в набор узлов или ещё и в probe). sink.io() должен быть инициализирован базовым
// входом (узлы/глубина/constraints); после возврата io() содержит уплотнённый вход. Возвращает stats.
RefineStats refine(const TinField &tin, const RefineParams &params, InsertSink &sink);

} // namespace leadline
