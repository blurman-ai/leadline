#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline

{

// Flow accumulation over TIN (027): Priority-Flood routing (Barnes, Lehman & Mulla 2014) guarantees that
// EVERY face drains to domain boundary, pits drain through saddle (BREACH, depths do NOT change — no filling,
// spec §6.2); then accumulation by flow-DAG traversal in topo order (Kahn). A_i = Δ_i + Σ A_contributors
// (Tarboton-Baker 2008 master recursion); SCA a=A/b (Moore et al. 1991). Deterministic (ready/PQ-ties by
// face-index). sink — interior of real (breach) depression: accumulation not lost, but low confidence.
struct FlowAccum
{
  std::vector<double> area;  // A_i — upslope contributing area, m² (including own Δ)
  std::vector<double> sca;   // a_i = A_i / b_i — specific catchment area, m (b = out-flow edge length)
  std::vector<double> slope; // S_i = |grad depth| from 026 (for slope-area channel threshold)
  std::vector<char> sink;    // 1 = face in cycle/depression (accumulation incomplete; NOT filled — flag)
};

[[nodiscard]] FlowAccum flowAccumulate(const TinField &tin, const Dcel &dcel);

} // namespace leadline
