#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "validate/geometry_inspection_case.h"
#include "validate/label_components.h"

namespace leadline
{

struct InspectionExportConfig
{
  std::string runId;
  std::string hypothesis; // e.g. "current_089"
  std::string outDir;     // e.g. "build/audit/<run_id>/inspection"
};

// --- per-file writers (FILE* so they are testable via tmpfile, no real directories) ---

// inspection_cases.jsonl: one JSON object per line (the package index).
void writeCasesJsonl(std::FILE *out, const std::vector<InspectionCase> &cases);

// case_XXXX.md: NEUTRAL layout (P6.2) — predicted_label / hypothesis are revealed ONLY at the end,
// after the "what shape is this?" question, so a fresh reviewer is not anchored.
void writeCaseMarkdown(std::FILE *out, const InspectionCase &ic, const LabelComponent &comp,
                       const std::string &hypothesis);

// case_XXXX_component.json: the component summary.
void writeComponentJson(std::FILE *out, const LabelComponent &comp);

// --- top-level: create outDir and write the whole package. Returns number of cases written. ---
// Each case in `cases` must reference a valid component index in `components` (component id == index).
[[nodiscard]] int writeInspectionPackage(const InspectionExportConfig &cfg, const std::vector<InspectionCase> &cases,
                                         const std::vector<LabelComponent> &components);

} // namespace leadline
