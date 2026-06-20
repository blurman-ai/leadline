#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// Геоморфометрия грани: градиент P1-плоскости + наклон + compass-экспозиция. Глубина — вниз
// положительна, поэтому aspect — направление ПАДЕНИЯ (downhill = в сторону большей глубины).
struct FaceSlope
{
  double dzdx;  // ∂z/∂x
  double dzdy;  // ∂z/∂y
  double slope; // atan(|grad z|), радианы
  double aspect; // compass [0,360): N(+y)=0, E(+x)=90; -1 если грань плоская (нет направления)
};

// Градиент P1-плоскости грани: grad z из трёх угловых глубин; 2A (знаменатель) — точная знаковая
// площадь (int64, orient2d≠0 у граней CDT гарантирует деление), поле — double.
[[nodiscard]] FaceSlope faceSlope(const TinField &tin, int face);

// То же для всех граней (один O(F) проход).
[[nodiscard]] std::vector<FaceSlope> faceSlopes(const TinField &tin);

} // namespace leadline
