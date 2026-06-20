#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "geomorph/anisotropy.h"
#include "geomorph/slope.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Параметры анизотропной интерполяции (калиброванные константы, см. DECISIONS — стоп-флаг 030).
struct AnisoParams
{
  double aMax = 4.0; // макс. вытяжение ядра вдоль структуры при coherence=1
  int kRing = 2;     // радиус соседства (хопов по сетке) для steering-ядра
};

// Предрасчёт по сетке: per-face градиенты, per-vertex направления, инцидентность вершина→полурёбра.
struct AnisoField
{
  std::vector<FaceSlope> grads;
  std::vector<DirectionField> dirs;
  std::vector<std::vector<int>> incident; // incident[v] = полурёбра с origin v
  AnisoParams params;
};

[[nodiscard]] AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, AnisoParams params = {});

// Узлы в пределах k хопов по сетке от seeds, НЕ пересекая стенные рёбра (поддержка steering-ядра и
// квадратичного фита обрывается на стене). Детерминирован. Переиспользуется детектором кривизны.
[[nodiscard]] std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds,
                                          int k);

// Steered-оценка глубины в точке q (грань face её содержит). В исходной вершине — её глубина
// (hard-pin, originals-exact); иначе выпуклое steered-среднее по k-ring оригинальных узлов,
// ЖЁСТКО зажатое в [min,max] угловых глубин грани (bracket сохранён по построению).
[[nodiscard]] double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
