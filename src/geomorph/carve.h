#pragma once

#include <vector>

#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/thalweg.h"
#include "tin_field.h"

namespace leadline
{

// Carving тальвегов (029, ANUDEM descending-chain, досье §6.2/§6.4).
//
// Тальвег из 028 (traceNetworkPruned) идёт ПО существующим вершинам/рёбрам TIN — это путь по
// узлам чарта, не Steiner-цепочка. На этом шаге carving = (1) пометить рёбра тальвега как
// constrained immutable break-edges в выходном CdtInput, чтобы re-триангуляция их не флипала
// (защита от Steiner-explosion, §6.7); (2) форсировать монотонный спуск глубины вдоль линии
// (descending chain). Знак: дно глубже = ниже, спуск = РОСТ глубины (§6.7). Монотонная цель —
// running-max глубины от истока (мельче) к outlet (глубже); §6.2 ANUDEM.
//
// ZERO tolerance на исходные узлы: ВСЕ вершины тальвега здесь — исходные узлы чарта, двигать их
// нельзя. Поэтому carved-глубина у исходной вершины НЕ применяется к её depth (остаётся точной);
// нарушения монотонности лишь ДИАГНОСТИРУЮТСЯ (устранение — carveThalwegsSteiner ниже).
// filling запрещён (§6.7): глубину не уменьшаем (дно не мельчим). carved-target держится в
// DEPARE-bracket исходных контуров (12 м между 10/15 не покидает [10,15]).

// Цель монотонного спуска по одной вершине тальвега.
struct CarvePoint
{
  int vertex = -1;          // индекс вершины TIN (= индекс узла в CdtInput)
  double origDepth = 0.0;   // исходная глубина узла (immutable, не трогаем)
  double targetDepth = 0.0; // монотонная цель (running-max вдоль линии, clamp в bracket)
  bool violated = false; // origDepth < targetDepth: вершина мельче монотонной огибающей (ложный барьер)
};

// Один carved-тальвег: упорядоченный профиль (исток→outlet) + пометки нарушений.
struct CarvedChain
{
  std::vector<CarvePoint> points;
};

// Результат carving по всей сети каналов.
struct CarveResult
{
  CdtInput input; // копия входа, рёбра тальвегов помечены constrained (immutable)
  std::vector<CarvedChain> chains; // профили глубины (для гейта/диагностики), исток→outlet
  int monotonicityViolationsBefore = 0; // нарушений монотонности до carving (вдоль линий)
  int monotonicityViolationsAfter = 0; // нарушений ПОСЛЕ (исходные узлы не двигаем → == before)
  int edgesMarked = 0;                 // тальвег-рёбер, добавленных как constrained
  int bracketViolations = 0; // carved-target вне DEPARE-bracket (target держим в bracket → 0)
};

// Carve тальвеги network как constrained break-edges + descending-chain диагностика.
// in — исходный CdtInput (его nodes выровнены с tin.ct.mesh.vertices по индексам). levels —
// уровни контуров чарта (sorted/unsorted) для DEPARE-bracket. Детерминирован.
[[nodiscard]] CarveResult carveThalwegs(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &network,
                                        const CdtInput &in, const std::vector<double> &levels);

// --- Шаг 2 (029): реальное УСТРАНЕНИЕ ложных барьеров Steiner breach-around ----------------
//
// carveThalwegs лишь ДИАГНОСТИРУЕТ барьеры (исходные узлы immutable). Здесь барьер устраняется,
// не двигая исходный узел: вокруг мелкого узла-барьера v на тальвеге prev→v→next вставляются две
// НОВЫЕ Steiner-вершины — s1 на ребре (prev,v), s2 на ребре (v,next) — и проводится descending
// chain prev→s1→s2→next, МИНУЯ v (ANUDEM §6.4 шаг 5–6: цепочка из вставленных вершин). На реальном
// (не коллинеарном) тальвеге отрезок s1–s2 не задевает v. Глубина s1=s2 = монотонная огибающая в
// DEPARE-bracket (descending-chain цель; для ВСТАВЛЕННОЙ точки z_orig нет → своей числовой
// tolerance НЕ вводим, Hutchinson 1989 §6.2). Steiner-координата = середина ребра, целочисленная
// (snap ≤1 клетки — v2-relax, DECISIONS 2026-06-22). TIN пересобирается delaunayConstrained
// (публичный API, ядро не трогаем). Breach, дающий crossing-constraint, ПРОПУСКАЕТСЯ (барьер
// остаётся; over-carving не форсируем, §6.7). ИСХОДНЫЕ узлы — ZERO deviation (координата+глубина),
// filling запрещён (глубину не уменьшаем). Опускаются ТОЛЬКО Steiner-вершины. Детерминирован.
struct SteinerCarveResult
{
  CdtInput input; // вход с добавленными Steiner-узлами + constrained цепочкой обхода барьеров
  std::vector<CarvedChain> chainsBefore; // профили ДО (исходная геометрия) — для гейта
  std::vector<CarvedChain> chainsAfter; // профили ПОСЛЕ (барьер обойдён Steiner-вершинами)
  int violationsBefore = 0;             // нарушений монотонности до вставки
  int violationsAfter = 0;   // после (целевой: 0; на дне может остаться при skip)
  int steinerInserted = 0;   // вставлено Steiner-вершин (2 на ПРИНЯТЫЙ breach)
  int bracketViolations = 0; // carved-target вне bracket (держим в bracket → 0)
};

[[nodiscard]] SteinerCarveResult carveThalwegsSteiner(const TinField &tin, const Dcel &dcel,
                                                      const std::vector<SurfacePath> &network, const CdtInput &in,
                                                      const std::vector<double> &levels);

} // namespace leadline
