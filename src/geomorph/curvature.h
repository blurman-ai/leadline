#pragma once

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Знаковая plan-кривизна поверхности в точке q (грань face её содержит). Локальный квадратичный
// фит по k-ring (изотропные веса) -> вторые производные -> kc. ЗНАК различает то, что structure
// tensor путает (g·gᵀ знак теряет): kc<0 КАНАЛ (глубже в центре коридора), kc>0 ГРЕБЕНЬ/банка
// (мельче), |kc|→0 транзитный склон (ничего не достраивать). Плоская грань / нет градиента -> 0.
// Источник: Peckham 2011, Mitasova-Hofierka 1993 (DECISIONS, досье).
[[nodiscard]] double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
