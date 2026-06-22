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
// нарушения монотонности лишь ДИАГНОСТИРУЮТСЯ (нужна Steiner-вставка — следующий шаг, за рамки).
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

} // namespace leadline
