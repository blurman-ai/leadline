#pragma once

#include "chart.h"
#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "quantizer.h"
#include "tin_field.h"
#include "truth_field.h"

namespace leadline
{

// Собранная поверхность Стадии 4: CDT-TIN + DCEL + анизотропное поле + квантайзер + исходный
// разреженный чарт. Единый источник для CLI stage4 и для вьювера — чтобы измеряемая и
// показываемая поверхности были одной и той же (passive data carrier).
struct Stage4Mesh
{
  TinField tin;
  Dcel dcel;
  AnisoField af;
  Quantizer quant;
  SparseChart chart;
};

// Построить Stage4Mesh из held-out truth (детерминированно). Truth — только для извлечения
// разреженного чарта (контуры/соундинги), не как вход поверхности. targetScaleDenom>0 прореживает
// синтетические контуры под масштаб (086), чтобы densify-задача не вырождалась; 0 = сырой вход.
[[nodiscard]] Stage4Mesh buildStage4Mesh(const TruthField &truth, double targetScaleDenom = 0.0);

// Построить Stage4Mesh из уже готового разреженного чарта (реальный ENC или синтетика): cdt -> wall-depth
// -> tin -> dcel -> aniso, квантайзер из chart.scale/origin, СВОИ стены чарта. Единый чарт->меш для CLI
// stage4, headline_real и пробы #103, чтобы измеряемая поверхность была одной и той же.
[[nodiscard]] Stage4Mesh buildMeshFromChart(const SparseChart &chart);

// Геоморф-глубина Стадии 4 в грани face в точке q: у граней, инцидентных стене, держит глубину до
// стены (vertical fault, 054 — резкий разрыв физичен, шов = сама стена), иначе анизотропная оценка.
// Единый сэмплер для grid-экспорта (CLI stage4) и вьювера — показываемая и измеряемая поверхности
// одинаковы. wf = buildWallField(mesh.dcel, mesh.tin) (строить один раз).
[[nodiscard]] double geomorphDepthAt(const Stage4Mesh &mesh, const WallField &wf, int face, Point q);

} // namespace leadline
