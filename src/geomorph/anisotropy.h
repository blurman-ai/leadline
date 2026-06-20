#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/slope.h"
#include "tin_field.h"

namespace leadline
{

// Доминирующее направление и когерентность локального поля градиента в вершине (structure tensor).
// theta — угол доминирующего собственного вектора (рад); coherence c=(λ1−λ2)/(λ1+λ2) ∈ [0,1]:
// →1 чёткое направление (склон/борт канала), →0 изотропно/неоднозначно (плоское/седло).
struct DirectionField
{
  double theta;
  double coherence;
};

// Замкнутый 2×2-eigensolve симметричной PSD-матрицы S=[[a,b],[b,d]] (масштаб не важен — выход по
// отношениям). Возвращает угол доминирующего собственного вектора и когерентность.
[[nodiscard]] DirectionField solve2x2(double a, double b, double d);

// Per-vertex structure tensor S(v)=Σ A_f g_f g_fᵀ по 1-ring (веса — площади граней), затем
// solve2x2. faceGrads — per-face градиенты (faceSlopes). Один O(E)-проход, детерминирован.
[[nodiscard]] std::vector<DirectionField> vertexDirections(const TinField &tin, const Dcel &dcel,
                                                           const std::vector<FaceSlope> &faceGrads);

} // namespace leadline
