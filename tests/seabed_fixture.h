#pragma once

// Общая ленивая фикстура аналитической сцены (задача 097, путь 2): строит truth + Stage4Mesh
// для дефолтных SeabedParams ОДИН раз на каждый GridSpec и кэширует. Десятки read-only тестов
// перестраивали один и тот же mesh (~80 мс каждый) — теперь делят построение.
//
// ТОЛЬКО для read-only тестов: всё внутри отдаётся как const&, и потребители mesh (locateFace,
// baryDepth, geomorphDepthAt, buildWallField, classifyCritical, …) берут const — поэтому тип-система
// сама запрещает мутацию. Тест, которому нужно построить mesh ДВАЖДЫ (детерминизм) или изменить его
// (refine/sliver), фикстуру не использует, а строит свой через buildStage4Mesh.

#include <map>
#include <tuple>

#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

namespace lltest
{

struct AnalyticScene
{
  leadline::TruthField truth;
  leadline::Stage4Mesh mesh;
};

inline const AnalyticScene &sharedAnalyticScene(const leadline::GridSpec &spec)
{
  using Key = std::tuple<int, int, double, double, double, double>;
  static std::map<Key, AnalyticScene> cache;
  const Key key{spec.nx, spec.ny, spec.x0, spec.y0, spec.dx, spec.dy};
  auto it = cache.find(key);
  if (it == cache.end())
  {
    leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
    leadline::Stage4Mesh mesh = leadline::buildStage4Mesh(truth);
    it = cache.emplace(key, AnalyticScene{std::move(truth), std::move(mesh)}).first;
  }
  return it->second;
}

} // namespace lltest
