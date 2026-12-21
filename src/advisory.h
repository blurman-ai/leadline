#pragma once

namespace leadline
{

// Advisory framing required on every depth-bearing output (BRIEF §0.5, AGENTS.md rule 6).
// The banner is the figure/CLI headline; the disclaimer is the sentence embedded in exported
// metadata (GeoJSON, Markdown reports).
inline constexpr const char *kAdvisoryBanner =
    "ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH";
inline constexpr const char *kAdvisoryDisclaimer =
    "Advisory reconstruction layer for simulation and appraisal — never authoritative navigation depth";

} // namespace leadline
