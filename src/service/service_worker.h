#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <optional>
#include <string>

#include "densify.h"
#include "export/tension_recompute.h"
#include "interpolate/tension_surface.h"
#include "params/param_schema.h"

namespace leadline::service
{

inline constexpr int kWorkerProtocolVersion = 1;

// Versioned JSON-lines worker protocol v1. The worker is deliberately synchronous inside one
// process: the gateway owns concurrency by running a pool, and cancellation of an active solve is
// process termination there. `cancel` here removes a prepared/solved cache entry by id.
class ServiceWorker
{
public:
  [[nodiscard]] std::string handleLine(const std::string &line);

  // Request/record types are public inside this service-internal header so protocol parsing and
  // serialization helpers can remain small free functions instead of one oversized class method.
  struct PreparedChart
  {
    SparseChart chart;
    CdtInput input;
    TinField baseTin;
    ChartForms forms;
    std::optional<TensionOdtCache> tensionCache;
    surface::SurfaceMethod method = surface::kDefaultSurfaceMethod;
    SurfaceParams params;
    std::uint64_t lastUsed = 0;
  };

  struct SolveRecord
  {
    SparseChart chart;
    SurfaceBuild surface;
    OutputProvenance provenance;
    bool pinned = false;
    std::uint64_t lastUsed = 0;
  };

  struct PreparedKey
  {
    std::string chartPath;
    std::optional<std::array<double, 4>> crop;
    std::string method;
    SurfaceParams params;
  };

private:
  [[nodiscard]] std::string dispatchOp(const std::string &id, const params::JsonValue &root, const std::string &op);
  [[nodiscard]] std::string handlePrepare(const std::string &id, const params::JsonValue &root);
  [[nodiscard]] std::string handleSolve(const std::string &id, const params::JsonValue &root);
  [[nodiscard]] std::string handleExportOrMetrics(const std::string &id, const params::JsonValue &root,
                                                  bool exportScene);
  [[nodiscard]] std::string handleCancel(const std::string &id, const params::JsonValue &root);
  [[nodiscard]] std::string handleRecompute(const std::string &id, const params::JsonValue &root);
  [[nodiscard]] const PreparedChart &prepare(const PreparedKey &key, bool &cacheHit, std::string &cacheKey);
  [[nodiscard]] SolveRecord solve(const PreparedChart &prepared, surface::SurfaceMethod method,
                                  const SurfaceParams &params);
  void evictPrepared();
  void evictSolves();

  static constexpr std::size_t kMaxPrepared = 4;
  static constexpr std::size_t kMaxSolves = 4;
  std::map<std::string, PreparedChart> prepared_;
  std::map<std::string, SolveRecord> solves_;
  std::uint64_t useCounter_ = 0;
  std::uint64_t nextPrepared_ = 1;
  std::uint64_t nextSolve_ = 1;
  std::map<std::string, std::string> preparedIds_;
  TensionRecomputeSession recompute_;
};

// Runs protocol v1 on stdin/stdout until EOF. Each input line produces exactly one output line.
int runServiceWorker(std::istream &in, std::ostream &out);

} // namespace leadline::service
