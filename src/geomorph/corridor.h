#pragma once

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Класс коридора в плане по ЗНАКУ морфологии. Знако-слепая coherence канал и гребень не
// различает (g·gᵀ теряет знак) — здесь знак даёт plan-кривизна, подтверждённый правилом пары линий.
enum class Corridor
{
  Slope, // |kc|≤τ или знаки флангов расходятся -> транзитный склон, ничего не достраивать
  Channel, // kc<0 и обе стороны мелеют наружу -> русло (глубже в центре)
  Ridge // kc>0 и обе стороны углубляются наружу -> гребень/банка (мельче в центре)
};

// Порог знаковой кривизны и дистанция зондирования флангов (калиброванные — DECISIONS, стоп-флаг 051).
struct CorridorParams
{
  double tau = 0.05; // |kc| ниже -> склон
  double probe = 1.5; // зонд фланга = probe × средняя длина ребра грани (поперёк коридора)
};

// Неизменяемый вид на меш + поле анизотропии — чтобы не таскать три ссылки по отдельности.
struct CorridorView
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

// Классифицировать грань face в точке q. Знаковая plan-кривизна даёт кандидата (канал kc<0 /
// гребень kc>0); правило ПАРЫ ЛИНИЙ подтверждает по знаку dz/dn с обеих сторон поперёк коридора
// (направление поперёк = доминанта structure tensor): обе мелеют наружу = канал, обе углубляются
// = гребень, знаки расходятся / фланг вне оболочки -> Slope. Источник: Peckham 2011; правило
// согласованного знака пары изолиний — общий геоморфологический принцип. См. DECISIONS 051.
[[nodiscard]] Corridor classifyCorridor(const CorridorView &view, int face, Point q, CorridorParams params = {});

} // namespace leadline
