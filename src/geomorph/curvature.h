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

// Мульти-масштабная нечёткая принадлежность точки к «банке/гребню» (выпуклый peak/ridge), ∈[0,1].
// Single-scale plan-curvature НЕ локализует банку: сильная kc рассыпана по плечам канала/меандра
// (JOURNEY 29, тест bank_membership_singlescale_does_not_localize). Реальный пик выпукл на ДИАПАЗОНЕ
// масштабов сглаживания, шум/плечо — лишь на одном. Считаем знак plan-curvature на нескольких
// радиусах k-ring (1..kMax) с пропорционально растущим масштабом гауссовых весов и агрегируем долю
// масштабов с kc>0 в fuzzy-членство. Источники: Wood 1996 (морфометрия peak/pit/… по квадрике);
// Fisher, Wood & Cheng 2004 «Where is Helvellyn?» (суммирование булевых принадлежностей по масштабам
// в fuzzy peak-membership); Lecours et al. 2016 (мульти-масштаб для морской геоморфометрии). DECISIONS.
[[nodiscard]] double bankMembershipAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
