#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline

{

// Накопление стока по TIN (027): обход flow-DAG граней в топологическом порядке (Kahn, по indegree-0),
// confluence-грань эмитится только после ВСЕХ контрибьюторов. Single-flow-direction из 026 (вся площадь
// грани уходит в одну downstream-грань, P=1). Источник: Tarboton & Baker (2008), master recursion
// A_i = r_i·Δ_i + Σ P_ki·A_k; SCA a=A/b (Moore et al. 1991). Детерминирован (ready-набор по face-index).
struct FlowAccum
{
  std::vector<double> area;  // A_i — upslope contributing area, м² (включая собственную Δ)
  std::vector<double> sca;   // a_i = A_i / b_i — specific catchment area, м (b = длина out-flow ребра)
  std::vector<double> slope; // S_i = |grad depth| из 026 (для slope-area порога русла)
  std::vector<char> sink; // 1 = грань в цикле/депрессии (накопление неполно; НЕ заполняем — flag)
};

[[nodiscard]] FlowAccum flowAccumulate(const TinField &tin, const Dcel &dcel);

} // namespace leadline
