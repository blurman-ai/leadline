#pragma once

#include <vector>

#include "chart.h"
#include "geomorph/feature_label.h"
#include "stage4.h"

namespace leadline
{

// Поддержка фич данными (089/#103/#5): отделяет уверенную метку от «uncertain». Классификатор #089
// решает форму грани; этот слой решает, ОПИРАЕТСЯ ли фича на исходные данные (контур-брэкет или плотность
// промеров) — чтобы рендер/перепись честно показывали uncertain. Раньше дублировалось в inspect_at /
// geometry_inspection_export; единый источник истины здесь.

// Метка каждой грани базовой CDT (параллельно mesh.tin.ct.mesh.triangles). Центроид грани -> classifyFace.
[[nodiscard]] std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh);

// Уникальные уровни исходных контуров чарта (возрастающие). Эталон вертикального брэкетинга.
[[nodiscard]] std::vector<double> chartLevelsUnique(const SparseChart &chart);

// Параметры опоры (passive carrier). levels — по значению (без dangling-ссылки на чужой вектор).
struct Support
{
  std::vector<double> levels;
  double maxGap = 0.0;
  double soundingRadius = 0.0;
};

// Порог опоры из чарта: maxGap = kGapFactor x медианный интервал контуров; при <2 уровней —
// радиус опоры по медианной плотности промеров (S-44 / Tobler 1987). Детерминировано.
[[nodiscard]] Support makeSupport(const Stage4Mesh &mesh, const std::vector<double> &levels);

// Грань Channel/Ridge «поддержана» по СКЛОН-НЕЗАВИСИМЫМ признакам: не щепка И ЛИБО глубина забрэкечена
// исходными контурами (интервал <= maxGap), ЛИБО — без контуров — сидит на промерах. Иначе uncertain.
[[nodiscard]] bool featureSupported(const Stage4Mesh &mesh, int face, const Support &sup);

} // namespace leadline
