#include "validate/geometry_inspection_case.h"

#include <algorithm>
#include <cstdio>

namespace leadline
{

namespace
{

constexpr int kSmallComponentFaces = 4; // a (non-single-face) component this small is suspicious
constexpr double kElongatedRatio = 6.0; // bbox aspect ratio at/above this is suspicious

// Append the static suspicion reasons for one component and accumulate its score.
void scoreComponent(const LabelComponent &c, std::vector<SelectionReason> &reasons, int &score)
{
  if (c.oneFaceWide)
  {
    reasons.push_back(SelectionReason::SingleFaceComponent);
    score += 3;
  }
  if (c.touchesWall)
  {
    reasons.push_back(SelectionReason::NearWall);
    score += 3;
  }
  if (c.touchesDomainFrame)
  {
    reasons.push_back(SelectionReason::NearDomainFrame);
    score += 2;
  }
  if (!c.oneFaceWide && c.faces <= kSmallComponentFaces)
  {
    reasons.push_back(SelectionReason::SmallComponent);
    score += 1;
  }
  if (c.elongation >= kElongatedRatio)
  {
    reasons.push_back(SelectionReason::Elongated);
    score += 1;
  }
}

InspectionCase makeCase(const LabelComponent &c, std::vector<SelectionReason> reasons, int score)
{
  InspectionCase ic;
  ic.componentId = c.id;
  ic.label = c.label;
  ic.faces = c.faces;
  ic.bboxMinX = c.bboxMinX;
  ic.bboxMinY = c.bboxMinY;
  ic.bboxMaxX = c.bboxMaxX;
  ic.bboxMaxY = c.bboxMaxY;
  ic.reasons = std::move(reasons);
  ic.suspicion = score;
  return ic;
}

} // namespace

const char *selectionReasonName(SelectionReason r)
{
  switch (r)
  {
  case SelectionReason::SingleFaceComponent:
    return "single_face_component";
  case SelectionReason::NearDomainFrame:
    return "near_domain_frame";
  case SelectionReason::NearWall:
    return "near_wall";
  case SelectionReason::SmallComponent:
    return "small_component";
  case SelectionReason::Elongated:
    return "elongated";
  }
  return "unknown";
}

std::string caseId(int index)
{
  char buf[16];
  std::snprintf(buf, sizeof(buf), "case_%04d", index);
  return buf;
}

std::vector<InspectionCase> selectInspectionCases(const std::vector<LabelComponent> &comps, int maxCases)
{
  std::vector<InspectionCase> cases;
  for (const LabelComponent &c : comps)
  {
    std::vector<SelectionReason> reasons;
    int score = 0;
    scoreComponent(c, reasons, score);
    if (score > 0)
    {
      cases.push_back(makeCase(c, std::move(reasons), score));
    }
  }
  std::stable_sort(cases.begin(), cases.end(), [](const InspectionCase &a, const InspectionCase &b)
                   { return a.suspicion != b.suspicion ? a.suspicion > b.suspicion : a.componentId < b.componentId; });
  if (maxCases >= 0 && static_cast<int>(cases.size()) > maxCases)
  {
    cases.resize(static_cast<std::size_t>(maxCases));
  }
  for (std::size_t i = 0; i < cases.size(); ++i)
  {
    cases[i].id = caseId(static_cast<int>(i) + 1);
  }
  return cases;
}

} // namespace leadline
