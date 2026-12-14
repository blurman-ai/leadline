#pragma once

// Shared lazy fixture for an analytic scene (task 097, path 2): builds truth + Stage4Mesh
// for default SeabedParams ONCE per GridSpec and caches it. Dozens of read-only tests
// used to rebuild the same mesh (~80 ms each) — now they share the build.
//
// ONLY for read-only tests: everything is returned as const&, and mesh consumers (locateFace,
// baryDepth, geomorphDepthAt, buildWallField, classifyCritical, …) take const — so the type system
// itself forbids mutation. A test that needs to build mesh TWICE (determinism) or modify it
// (refine/sliver) does not use the fixture but builds its own via buildStage4Mesh.

#include <map>
#include <tuple>

#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"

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
