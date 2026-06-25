#include <algorithm>
#include <vector>

#include "geomorph/feature_label.h"
#include "test_harness.h"
#include "validate/geometry_inspection_case.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

LabelComponent comp(int id, BathyFeature label, int faces, bool oneFace, bool wall, bool frame, double elong)
{
  LabelComponent c;
  c.id = id;
  c.label = label;
  c.faces = faces;
  c.oneFaceWide = oneFace;
  c.touchesWall = wall;
  c.touchesDomainFrame = frame;
  c.elongation = elong;
  return c;
}

bool hasReason(const InspectionCase &ic, SelectionReason r)
{
  return std::find(ic.reasons.begin(), ic.reasons.end(), r) != ic.reasons.end();
}

} // namespace

LL_TEST(inspection_case_id_format)
{
  CHECK(caseId(1) == "case_0001");
  CHECK(caseId(42) == "case_0042");
  CHECK(caseId(1234) == "case_1234");
}

LL_TEST(inspection_case_reason_names)
{
  CHECK(std::string(selectionReasonName(SelectionReason::SingleFaceComponent)) == "single_face_component");
  CHECK(std::string(selectionReasonName(SelectionReason::NearWall)) == "near_wall");
  CHECK(std::string(selectionReasonName(SelectionReason::NearDomainFrame)) == "near_domain_frame");
}

// A clean big component is not selected; suspicious ones are, ranked by suspicion.
LL_TEST(inspection_case_selects_and_ranks)
{
  std::vector<LabelComponent> comps;
  comps.push_back(comp(0, BathyFeature::Slope, 100, false, false, false, 1.5)); // clean -> skip
  comps.push_back(comp(1, BathyFeature::Bank, 1, true, true, false, 1.2));      // single-face + wall = score 6
  comps.push_back(comp(2, BathyFeature::Channel, 3, false, false, false, 1.1)); // small = score 1
  comps.push_back(comp(3, BathyFeature::Flat, 10, false, false, true, 2.0));    // near-frame = score 2

  const auto cases = selectInspectionCases(comps, 10);

  REQUIRE(cases.size() == 3);       // component 0 excluded
  CHECK(cases[0].componentId == 1); // highest suspicion first
  CHECK(cases[0].id == "case_0001");
  CHECK(hasReason(cases[0], SelectionReason::SingleFaceComponent));
  CHECK(hasReason(cases[0], SelectionReason::NearWall));
  CHECK(cases[1].componentId == 3); // score 2
  CHECK(cases[2].componentId == 2); // score 1
}

// maxCases caps the result to the top-N.
LL_TEST(inspection_case_maxcases_cap)
{
  std::vector<LabelComponent> comps;
  comps.push_back(comp(1, BathyFeature::Bank, 1, true, true, false, 1.2));
  comps.push_back(comp(2, BathyFeature::Channel, 3, false, false, false, 1.1));
  comps.push_back(comp(3, BathyFeature::Flat, 10, false, false, true, 2.0));

  const auto cases = selectInspectionCases(comps, 1);

  REQUIRE(cases.size() == 1);
  CHECK(cases[0].componentId == 1); // the single most suspicious
}
