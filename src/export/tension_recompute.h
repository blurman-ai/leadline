#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "chart.h"
#include "debug/probe.h"
#include "geomorph/chart_forms.h"
#include "interpolate/tension_surface.h"
#include "params/provenance.h"
#include "stage4_mesh.h"

namespace leadline
{

struct RecomputePreset
{
  std::string id;
  std::string label;
  std::string chartPath;
  bool hasCrop = false;
  std::array<double, 4> crop{0.0, 0.0, 0.0, 0.0}; // x0, y0, x1, y1 in world metres
  double holdoutLevel = 0.0;                      // <= 0 disables holdout comparison
};

struct TensionRecomputeRequest
{
  std::string preset; // if non-empty, resolves chartPath/crop/holdout from presets
  std::string chartPath;
  std::optional<std::array<double, 4>> crop; // x0, y0, x1, y1 in world metres
  double holdoutLevel = 0.0;
  TensionSurfaceParams params;
};

struct TensionRecomputeMetrics
{
  double usedDepthPower = 1.0;
  double reconMeanM = 0.0;
  double refMeanM = 0.0;
  double p95M = 0.0;
  double wallMs = 0.0;
  int originalNodes = 0;
  int freeNodes = 0;
  double holdoutLevel = 0.0;
  bool hasHoldout = false;
};

struct RecomputeOutput
{
  DebugScene scene;
  TensionRecomputeMetrics metrics;
  std::string presetId;
  std::string label;
  double maxOriginalDiffM = 0.0; // invariant check: must be 0.0
  OutputProvenance provenance;
};

// Built-in viewer presets for interactive geomorphology knob exploration (#160).
[[nodiscard]] const std::vector<RecomputePreset> &recomputePresets();
[[nodiscard]] std::optional<RecomputePreset> findRecomputePreset(const std::string &id);

// Crop a SparseChart to world bounding box [x0, x1] x [y0, y1] while preserving exact integer
// coordinates, scale/origin, and topology of retained features.
[[nodiscard]] SparseChart cropChart(const SparseChart &chart, double x0, double y0, double x1, double y1);

// Stateful session that caches the base naive mesh, holdout reference, and ODT-relaxed CDT per
// (chartPath, crop, holdoutLevel, mesh-shape params) so knob changes only re-run solveTensionSurface + densify.
// Bounded LRU: a long-running local viewer cannot accumulate one full scene per parameter combination.
class TensionRecomputeSession
{
public:
  struct CachedScene
  {
    SparseChart workChart;
    std::optional<Stage4Mesh> naiveMesh;
    ChartForms forms;
    TensionOdtCache odtCache;
    std::vector<bool> landMask;
    double holdoutLevel = 0.0;
    bool hasHoldout = false;
    std::vector<Segment> truthSegments;
    std::vector<Segment> naiveIsoSegments;
    std::vector<Segment> shallowSegments;
    std::vector<Segment> deepSegments;
    double reachM = -1.0;
    std::string label;
  };

  [[nodiscard]] RecomputeOutput recompute(const TensionRecomputeRequest &req);

private:
  struct CacheEntry
  {
    CachedScene scene;
    std::uint64_t lastUsed = 0;
  };

  const CachedScene &getOrPrepare(const TensionRecomputeRequest &req, std::string &presetIdOut);
  void evictLru();

  static constexpr std::size_t kMaxCachedScenes = 4;
  std::map<std::string, CacheEntry> cache_;
  std::uint64_t useCounter_ = 0;
};

// Serialize RecomputeOutput as JSON {"preset":..., "metrics":{...}, "scene":{...}}.
void writeRecomputeJson(const RecomputeOutput &out, std::ostream &os);

} // namespace leadline
