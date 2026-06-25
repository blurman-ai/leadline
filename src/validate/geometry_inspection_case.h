#pragma once

#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "validate/label_components.h"

namespace leadline
{

// Why a component was picked as an inspection case (static, label_components-derived criteria).
enum class SelectionReason
{
  SingleFaceComponent,
  NearDomainFrame,
  NearWall,
  SmallComponent,
  Elongated
};

[[nodiscard]] const char *selectionReasonName(SelectionReason r);

// Stable, deterministic id: caseId(1) == "case_0001".
[[nodiscard]] std::string caseId(int index);

// One selected inspection case (a suspicious connected component). Data carrier; no underscore.
struct InspectionCase
{
  std::string id;
  int componentId = -1;
  BathyFeature label = BathyFeature::Unknown;
  int faces = 0;
  double bboxMinX = 0.0;
  double bboxMinY = 0.0;
  double bboxMaxX = 0.0;
  double bboxMaxY = 0.0;
  std::vector<SelectionReason> reasons;
  int suspicion = 0; // sum of reason weights — deterministic ranking key
};

// Pick up to maxCases most-suspicious components as inspection cases, deterministically.
// Suspicion is scored from static criteria (single-face / near-wall / near-frame / small / elongated).
// Components with zero suspicion are skipped. Ranking: higher suspicion first, ties by componentId.
// Case ids are assigned in final ranked order.
[[nodiscard]] std::vector<InspectionCase> selectInspectionCases(const std::vector<LabelComponent> &comps, int maxCases);

} // namespace leadline
