#pragma once

#include <optional>
#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Направление стока на грань TIN: единичный антиградиент P1-плоскости в плане (downslope = в сторону
// БОЛЬШЕЙ глубины, вода течёт вниз) + модуль уклона. isFlat — почти горизонтальная грань (направления нет).
// Источник: gradient-of-plane (Tarboton 1997, per-facet slope vector; §4.2 досье), считается ПО грани TIN.
struct FaceFlow
{
  int face = -1;
  double dirX = 0.0; // единичный вектор стока в плане (downslope), (0,0) если isFlat
  double dirY = 0.0;
  double slope = 0.0; // |grad depth| = sqrt(dzdx²+dzdy²)
  bool isFlat = false;
};

// Направление стока одной грани (переиспользует per-face градиент глубины из 024 faceSlope).
[[nodiscard]] FaceFlow faceFlowDirection(const TinField &tin, int face);

// То же для всех граней (один O(F) проход; индекс = FaceId).
[[nodiscard]] std::vector<FaceFlow> faceFlowDirections(const TinField &tin);

// Полуребро грани, через которое выходит антиградиент (downstream-ребро): то, чья ВНЕШНЯЯ нормаль наиболее
// сонаправлена стоку (внешняя сторона определяется ТОЧНЫМ orient2d на вершинах грани, не float). nullopt:
// грань плоская/pit (сток не выходит ни через одно ребро) ЛИБО выход через СТЕНУ/границу оболочки (барьер).
[[nodiscard]] std::optional<int> downstreamEdge(const TinField &tin, const Dcel &dcel, int face);

} // namespace leadline
