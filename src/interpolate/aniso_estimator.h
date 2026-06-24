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

// Метод реконструкции глубины внутри грани (выбор способа апскейла; сравниваются на C1-линейке 057).
enum class SurfaceMethod
{
  MlsC0, // per-vertex MLS-поправка, барицентрический бленд — C0 (морщины по наклону)
  TangentBlend, // Σ λ_i (z_i + g_i·(q−p_i)) — бленд касательных плоскостей вершин, gradient-consistent
  CloughTocher  // истинный C1 (reduced HCT, §9.4) — позже
};

// Параметры анизотропной интерполяции (калиброванные константы, см. DECISIONS — стоп-флаг 030).
struct AnisoParams
{
  double aMax = 4.0; // макс. вытяжение ядра вдоль структуры при coherence=1
  int kRing = 2;     // радиус соседства (хопов по сетке) для steering-ядра
  SurfaceMethod method = SurfaceMethod::MlsC0;
  bool tension = true; // ужимать ли градиенты против CT-звона (063: режим управляемый, fidelity↔звон)
};

// Предрасчёт по сетке: per-face градиенты, per-vertex направления, инцидентность вершина→полурёбра,
// per-vertex z-градиент (площадно-усреднённый по 1-кольцу, для TangentBlend/Clough-Tocher).
struct AnisoField
{
  std::vector<FaceSlope> grads;
  std::vector<DirectionField> dirs;
  std::vector<std::vector<int>> incident;   // incident[v] = полурёбра с origin v
  std::vector<std::array<double, 2>> vgrad; // per-vertex (dz/dx, dz/dy) в grid-единицах
  std::vector<bool> wallNode; // v инцидентна wall-ребру: барьер для k-ring (054/§59)
  AnisoParams params;
};

[[nodiscard]] AnisoField buildAnisoField(const TinField &tin, const Dcel &dcel, AnisoParams params = {});

// Узлы в пределах k хопов по сетке от seeds, НЕ пересекая стенные рёбра (поддержка steering-ядра и
// квадратичного фита обрывается на стене). Детерминирован. Переиспользуется детектором кривизны.
// blockWalls=true -> узлы стены непроходимы (барьер): для оценки ГЛУБИНЫ стенсил не должен прыгать
// через разрыв (054/§59). Для кривизны/membership barrier НЕ нужен (default false) — иначе у стены
// ложная выпуклость.
[[nodiscard]] std::vector<int> kRingNodes(const AnisoField &af, const Dcel &dcel, const std::array<int, 3> &seeds,
                                          int k, bool blockWalls = false);

// Steered-оценка глубины в точке q (грань face её содержит). В исходной вершине — её глубина
// (hard-pin, originals-exact); иначе выпуклое steered-среднее по k-ring оригинальных узлов,
// ЖЁСТКО зажатое в [min,max] угловых глубин грани (bracket сохранён по построению).
[[nodiscard]] double anisoEstimateAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q);

} // namespace leadline
