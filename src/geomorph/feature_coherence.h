#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/feature_label.h"
#include "tin_field.h"

namespace leadline
{

// Порог «линейности» канала/гребня. Канал/гребень — ВЫТЯНУТЫЕ связные троги/гребни (Wood 1996), а не
// одиночные вогнутые/выпуклые грани: пофейсовый corridor шумит на plan-кривизне реального TIN и сыплет
// россыпь ложных Channel/Ridge (замер #103: 75% компонент ≤3 грани, медиана = 2). Пороги — относительные,
// тюнятся под гейт автора.
struct CoherenceParams
{
  int minFaces = 6;           // связная компонента меньше -> шум, не фича
  double minElongation = 2.0; // менее вытянутая (bbox long/short) -> клякса (яма/банка/склон), не линейная фича
};

// Демотировать в Slope грани Channel/Ridge, чья связная (DCEL same-label, стоп у стен/границы) компонента
// мелкая ИЛИ не вытянута. Pit/Bank/Slope/Flat не трогаются (Pit/Bank — точечные формы, показываются
// маркерами Морса, а не гранями). Вход не мутируется; возвращает отфильтрованные метки. Детерминировано.
[[nodiscard]] std::vector<BathyFeature> coherentFeatureLabels(const TinField &tin, const Dcel &dcel,
                                                              const std::vector<BathyFeature> &labels,
                                                              const CoherenceParams &params = {});

} // namespace leadline
