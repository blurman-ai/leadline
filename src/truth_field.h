#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "seabed.h"

namespace leadline
{

// Georeferencing for regular grid field (passive data carrier). Node (i, j) -> world point
// (x0 + i*dx, y0 + j*dy).
struct GridSpec
{
  int nx = 0;
  int ny = 0;
  double x0 = 0.0;
  double y0 = 0.0;
  double dx = 1.0;
  double dy = 1.0;
};

// Dense depth field — ONLY ground truth (BRIEF §1, §4), not pipeline input. Values
// row-major by j, then i.
class TruthField
{
public:
  explicit TruthField(const GridSpec &spec);

  [[nodiscard]] int nx() const { return spec_.nx; }
  [[nodiscard]] int ny() const { return spec_.ny; }
  [[nodiscard]] double dx() const { return spec_.dx; }
  [[nodiscard]] double dy() const { return spec_.dy; }
  [[nodiscard]] double worldX(int i) const { return spec_.x0 + i * spec_.dx; }
  [[nodiscard]] double worldY(int j) const { return spec_.y0 + j * spec_.dy; }
  [[nodiscard]] const GridSpec &spec() const { return spec_; }

  [[nodiscard]] double at(int i, int j) const { return values_[index(i, j)]; }
  void set(int i, int j, double v) { values_[index(i, j)] = v; }

  // Text grid format: line "nx ny x0 y0 dx dy", then ny rows of nx values.
  void writeText(const std::string &path) const;

  // Read field from same format (for real DTM converted at ingest boundary).
  static TruthField readText(const std::string &path);

private:
  [[nodiscard]] std::size_t index(int i, int j) const { return static_cast<std::size_t>(j) * spec_.nx + i; }

  GridSpec spec_;
  std::vector<double> values_;
};

// Sample analytical seabed to grid spec (truth).
TruthField sampleSeabed(const SeabedParams &p, const GridSpec &spec);

} // namespace leadline
