#pragma once

#include <array>
#include <optional>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Взвешенный локальный квадратичный фит z ≈ a + b·sx + c·sy + d·sx² + e·sx·sy + f·sy² в
// масштабированных локальных координатах s = (p − q)/h. weights выровнены с nodes. Возвращает
// 6 коэффициентов [a,b,c,d,e,f] или nullopt при <6 узлах / плохой обусловленности (caller -> P1).
// Общий движок: MLS-интерполяция берёт a (значение в q); знаковая кривизна — d,e,f.
[[nodiscard]] std::optional<std::array<double, 6>> fitLocalQuad(const TinField &tin, const std::vector<int> &nodes,
                                                                const std::vector<double> &weights, Point q, double h);

} // namespace leadline
