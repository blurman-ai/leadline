#pragma once

#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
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
// разреженного чарта (контуры/соундинги), не как вход поверхности.
[[nodiscard]] Stage4Mesh buildStage4Mesh(const TruthField &truth);

} // namespace leadline
