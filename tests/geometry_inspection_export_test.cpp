#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "test_harness.h"
#include "validate/geometry_inspection_case.h"
#include "validate/geometry_inspection_export.h"
#include "validate/label_components.h"

using namespace leadline;

namespace
{

std::string capture(const std::function<void(std::FILE *)> &fn)
{
  std::FILE *f = std::tmpfile();
  fn(f);
  std::rewind(f);
  std::string s;
  char buf[4096];
  std::size_t n = 0;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
  {
    s.append(buf, n);
  }
  std::fclose(f);
  return s;
}

InspectionCase bankWallCase()
{
  InspectionCase ic;
  ic.id = "case_0001";
  ic.componentId = 194;
  ic.label = BathyFeature::Bank;
  ic.faces = 1;
  ic.bboxMinX = 770.0;
  ic.bboxMinY = 452.0;
  ic.bboxMaxX = 820.0;
  ic.bboxMaxY = 512.0;
  ic.reasons = {SelectionReason::SingleFaceComponent, SelectionReason::NearWall};
  ic.suspicion = 6;
  return ic;
}

LabelComponent bankWallComp()
{
  LabelComponent c;
  c.id = 194;
  c.label = BathyFeature::Bank;
  c.faces = 1;
  c.bboxMinX = 770;
  c.bboxMinY = 452;
  c.bboxMaxX = 820;
  c.bboxMaxY = 512;
  c.touchesWall = true;
  c.oneFaceWide = true;
  c.elongation = 1.2;
  return c;
}

} // namespace

LL_TEST(inspection_export_jsonl_format)
{
  const std::vector<InspectionCase> cases{bankWallCase()};
  const std::string s = capture([&](std::FILE *f) { writeCasesJsonl(f, cases); });
  CHECK(s.find("\"case_id\":\"case_0001\"") != std::string::npos);
  CHECK(s.find("\"single_face_component\"") != std::string::npos);
  CHECK(s.find("\"near_wall\"") != std::string::npos);
  CHECK(s.find("\"predicted_label\":\"Bank\"") != std::string::npos);
  CHECK(s.find("\"entity\":\"component:194\"") != std::string::npos);
}

// P6.2: the case header is neutral — predicted_label is revealed AFTER the "what shape?" question.
LL_TEST(inspection_export_markdown_neutral)
{
  const InspectionCase ic = bankWallCase();
  const LabelComponent comp = bankWallComp();
  const std::string s = capture([&](std::FILE *f) { writeCaseMarkdown(f, ic, comp, "current_089"); });
  REQUIRE(s.find("## Question") != std::string::npos);
  REQUIRE(s.find("Predicted label") != std::string::npos);
  CHECK(s.find("Predicted label") > s.find("## Question"));
  CHECK(s.find("## Why selected") < s.find("## Question"));
}

LL_TEST(inspection_export_component_json)
{
  const LabelComponent comp = bankWallComp();
  const std::string s = capture([&](std::FILE *f) { writeComponentJson(f, comp); });
  CHECK(s.find("\"component_id\": 194") != std::string::npos);
  CHECK(s.find("\"label\": \"Bank\"") != std::string::npos);
  CHECK(s.find("\"touches_wall\": true") != std::string::npos);
  CHECK(s.find("\"one_face_wide\": true") != std::string::npos);
}
