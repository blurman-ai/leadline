#pragma once

// #174: Stage-6a product CLI `leadline report`. Runs the naive surface against the promoted product
// default on every input chart and writes deterministic validation/benchmark tables.

#include <string>
#include <vector>

namespace leadline::cli
{

struct ReportOptions
{
  double interval = 1.0;
  double maxDepth = 50.0;
  std::string truthGrid; // optional chart.grid path; empty = no held-out truth guard
  bool timings = false;  // also write timings.csv (wall times are NOT deterministic)
};

// Writes <outDir>/metrics.csv and <outDir>/metrics.md, plus timings.csv when options.timings.
// Returns 0 on success, non-zero when an input cannot be read or an output cannot be written.
int runReport(const std::vector<std::string> &chartPaths, const std::string &outDir, const ReportOptions &options);

} // namespace leadline::cli
