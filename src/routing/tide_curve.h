#pragma once

// #309: a tide curve for one place: height of the water above a named vertical datum against UTC.
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH

#include <cstdint>
#include <istream>
#include <string>
#include <vector>

namespace leadline::routing
{

// Where the heights come from. A synthetic curve is for tests; every output says which one it is.
enum class TideKind : std::uint8_t
{
  Prediction = 0,
  Synthetic = 1
};

[[nodiscard]] const char *tideKindName(TideKind kind);

struct TideSample
{
  std::int64_t utcS = 0; // seconds since 1970-01-01T00:00Z
  double heightM = 0.0;
};

struct TideCurve
{
  TideKind kind = TideKind::Synthetic;
  std::string station;
  std::string source;
  std::string datum;
  std::vector<TideSample> samples; // strictly increasing times, at least two
};

// The height between two samples is read on the chord. For a semidiurnal tide of 5 m range that is 0.001 m off with
// samples every 6 minutes and 0.08 m with samples every hour; a wider step is refused, high and low waters alone too.
inline constexpr std::int64_t kLargestTideStepS = 3600;

// Reads the text format of docs/ROUTE.md: KIND, STATION, SOURCE and DATUM lines, then `<UTC time> <height m>` rows.
// Throws std::invalid_argument with the reason on anything missing, malformed, out of order or too sparse.
[[nodiscard]] TideCurve readTideCurve(std::istream &in);

// "2027-01-20T19:27Z" <-> seconds since the epoch. parseUtc throws std::invalid_argument.
[[nodiscard]] std::int64_t parseUtc(const std::string &text);
[[nodiscard]] std::string formatUtc(std::int64_t utcS);

} // namespace leadline::routing
