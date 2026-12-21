#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

#include "contour_tin.h"
#include "contour_types.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "stage4_mesh.h"

namespace leadline
{

// Which field the sub-TIN samples: the geomorph surface, or the HSS profile prior (091; falls
// back to the naive P1 read where the strip is not rung-bounded, so H == N there — honest).
struct SubTinSpec
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  const LevelLines *ll; // nullptr = geomorph field
};

// Sampled surface as a marchable sub-TIN: every face carries a barycentric lattice of size k whose
// vertices sample the chosen field (the viewer's displayed lattice). Faces keep their own lattice
// copies — a C0 jump across a free edge then appears as a BREAK in the marched isobath,
// deliberately visible instead of averaged away. faces = optional subset (nullptr = all faces),
// so point_lab can march a local window only (#122).
[[nodiscard]] TinField sampledSubTin(const SubTinSpec &spec, int k, const std::vector<int> *faces = nullptr);

// The isobath eye's "mathematician's numbers" for one stitched isobath family at one level
// (#122; born in the isobath_gate, shared with point_lab): a cartographer rejects zigzag, so the
// jaggedness (mean |turning angle|) and fragmentation (components, tiny noise islands) ARE the
// quality surface.
struct IsoStats
{
  std::size_t components = 0;
  int tiny = 0;              // stitched polylines shorter than 20 m ("noise islands")
  double lengthM = 0.0;      // total length, world meters
  double meanTurnDeg = 0;    // mean |turning angle| per interior vertex; straight chain = 0
  int sharpTurns50 = 0;      // interior vertices with |turning angle| > 50 deg (#174)
  double turnDegPerKm = 0.0; // total |turning angle| in degrees per kilometre of stitched length (#174)
};

// Stats over stitched polylines of the segments; scale = grid units per world meter.
[[nodiscard]] IsoStats isoStats(const std::vector<Segment> &segs, double scale);

// Per-axis form for anisotropic charts: lengths and turning angles are measured after carrying each
// grid displacement to world metres by its own axis. The scalar form above is kept for callers whose
// metric contract is the historical representative-scale one; on an isotropic grid the two agree.
[[nodiscard]] IsoStats isoStatsPerAxis(const std::vector<Segment> &segs, double scaleX, double scaleY);

// IsoSeg (double grid) -> integer Segment (grid step is ~1 mm at scale 1000: sub-visual rounding),
// so stitching/length/turning reuse the one shared integer stitcher.
[[nodiscard]] std::vector<Segment> toSegments(const IsoLevel &iso);

// Shared deterministic FNV-1a 64-bit sample hashing primitive (#198).
constexpr std::uint64_t kFnv1aOffset = 14695981039346656037ULL;

inline void fnv1aHashInt64(std::uint64_t &h, std::int64_t v)
{
  const std::uint64_t u = static_cast<std::uint64_t>(v);
  for (int i = 0; i < 8; ++i)
  {
    h ^= (u >> (i * 8)) & 0xffULL;
    h *= 1099511628211ULL;
  }
}

inline void fnv1aHashRounded(std::uint64_t &h, double v)
{
  fnv1aHashInt64(h, static_cast<std::int64_t>(std::llround(v * 1.0e4)));
}

} // namespace leadline
