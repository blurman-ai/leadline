#pragma once

// #238: source-evidence channel axes (port of the #237 research detector rI3,
// backlog/glm/237/session3/candidates/axis_prototype_rI3_final.py).
//
// The detector reads an internal analysis grid of TIN P1 depths (AGENTS.md rule 2 exception,
// DECISIONS 2026-12-21) plus the chart's own soundings and contour segments in world metres.
// Only axes leave it: ordered polylines with a width and per-section source evidence. Depths,
// vertices and isobaths are never taken from the grid.

#include <array>
#include <cstddef>
#include <vector>

namespace leadline::channels
{

// Internal analysis grid: z[j * nx + i] is the TIN P1 depth (m, positive down) at
// (x0 + i * dx, y0 + j * dx); NaN where the TIN has no water face.
struct AnalysisGrid
{
  int nx = 0;
  int ny = 0;
  double dx = 1.0;
  double x0 = 0.0;
  double y0 = 0.0;
  std::vector<double> z;
};

// Chart sources in world metres (positive-down depths).
struct ChartSources
{
  std::vector<std::array<double, 3>> soundings;   // x, y, depth
  std::vector<std::array<double, 4>> contourSegs; // ax, ay, bx, by
  std::vector<double> contourLevel;               // one per segment
};

enum class SectionStatus : int
{
  Supported = 0,
  Weak = 1,
  Absent = 2,
  Insufficient = 3,
};

// Evidence of one axis section. NaN marks an unavailable quantity.
struct SectionEvidence
{
  SectionStatus status = SectionStatus::Insufficient;
  double marginM = 0.0; // centre minus higher bank (sounding-only axes: detrended anomaly)
  double centerZ = 0.0;
  double leftZ = 0.0;
  double rightZ = 0.0;
  double reliefM = 0.0;    // centre minus lower bank
  double thresholdM = 0.0; // significance bar T = max(0.02 z_rng, 0.5 m + 1 % depth)
  int nCentreSoundings = 0;
  double bracketLevel = 0.0; // NaN when no isobath brackets the section
  std::array<int, 2> bracketComp{-1, -1};
  bool unconstrained = false;
  bool extended = false; // geometry-only open-end extension (never supported)
  bool bridged = false;
};

struct ChannelAxis
{
  std::vector<std::array<double, 2>> points; // world m
  std::vector<double> widthM;
  std::vector<SectionEvidence> evidence;
};

[[nodiscard]] std::vector<ChannelAxis> detectChannelAxes(const AnalysisGrid &grid, const ChartSources &src);

// Whole-chart entry: the detector's significance bar and ridge threshold are scene-relative
// (0.02 x the scene depth range), validated on 2-20 km scenes. A whole chart is therefore cut into
// overlapping tiles of `tileCells` cells (core) plus `haloCells` on each side; every tile runs the
// detector on its own window and keeps only axis pieces inside its core. Tiles run on `threads`
// worker threads; the output order is deterministic (tile row-major, then detector order).
[[nodiscard]] std::vector<ChannelAxis> detectChannelAxesTiled(const AnalysisGrid &grid, const ChartSources &src,
                                                              int tileCells = 320, int haloCells = 96, int threads = 0);

} // namespace leadline::channels
