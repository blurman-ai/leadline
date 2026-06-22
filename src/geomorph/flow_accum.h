#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline

{

// Накопление стока по TIN (027): маршрутизация Priority-Flood (Barnes, Lehman & Mulla 2014) гарантирует, что
// КАЖДАЯ грань дренирует к границе домена, питы дренируют через седло (BREACH, глубины НЕ меняем — не filling,
// досье §6.2); затем накопление обходом flow-DAG в топопорядке (Kahn). A_i = Δ_i + Σ A_контрибьюторов
// (Tarboton-Baker 2008 master recursion); SCA a=A/b (Moore et al. 1991). Детерминирован (ready/PQ-ties по
// face-index). sink — внутренность реальной (breach) депрессии: накопление не теряем, но низкая confidence.
struct FlowAccum
{
  std::vector<double> area;  // A_i — upslope contributing area, м² (включая собственную Δ)
  std::vector<double> sca;   // a_i = A_i / b_i — specific catchment area, м (b = длина out-flow ребра)
  std::vector<double> slope; // S_i = |grad depth| из 026 (для slope-area порога русла)
  std::vector<char> sink; // 1 = грань в цикле/депрессии (накопление неполно; НЕ заполняем — flag)
};

[[nodiscard]] FlowAccum flowAccumulate(const TinField &tin, const Dcel &dcel);

} // namespace leadline
