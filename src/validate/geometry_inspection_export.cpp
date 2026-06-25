#include "validate/geometry_inspection_export.h"

#include <sys/stat.h>

#include "geomorph/feature_label.h"

namespace leadline
{

namespace
{

double centerX(const InspectionCase &ic) { return 0.5 * (ic.bboxMinX + ic.bboxMaxX); }
double centerY(const InspectionCase &ic) { return 0.5 * (ic.bboxMinY + ic.bboxMaxY); }
const char *boolStr(bool b) { return b ? "true" : "false"; }

// Create each directory level in a "/"-separated path (mkdir -p style). Existing levels are fine.
void makeDirs(const std::string &path)
{
  std::string acc;
  for (std::size_t i = 0; i < path.size(); ++i)
  {
    acc.push_back(path[i]);
    if ((path[i] == '/' || i + 1 == path.size()) && acc != "/" && !acc.empty())
    {
      ::mkdir(acc.c_str(), 0777);
    }
  }
}

void writeOneCaseFiles(const std::string &dir, const InspectionCase &ic, const LabelComponent &comp,
                       const std::string &hyp)
{
  const std::string md = dir + "/" + ic.id + ".md";
  if (std::FILE *f = std::fopen(md.c_str(), "w"))
  {
    writeCaseMarkdown(f, ic, comp, hyp);
    std::fclose(f);
  }
  const std::string cj = dir + "/" + ic.id + "_component.json";
  if (std::FILE *f = std::fopen(cj.c_str(), "w"))
  {
    writeComponentJson(f, comp);
    std::fclose(f);
  }
}

} // namespace

void writeCasesJsonl(std::FILE *out, const std::vector<InspectionCase> &cases)
{
  for (const InspectionCase &ic : cases)
  {
    std::fprintf(out, "{\"case_id\":\"%s\",\"reason_for_selection\":[", ic.id.c_str());
    for (std::size_t i = 0; i < ic.reasons.size(); ++i)
    {
      std::fprintf(out, "%s\"%s\"", i ? "," : "", selectionReasonName(ic.reasons[i]));
    }
    std::fprintf(out, "],\"entity\":\"component:%d\",\"predicted_label\":\"%s\"", ic.componentId,
                 featureName(ic.label));
    std::fprintf(out, ",\"centroid\":[%.3f,%.3f],\"bbox\":[%.3f,%.3f,%.3f,%.3f]", centerX(ic), centerY(ic), ic.bboxMinX,
                 ic.bboxMinY, ic.bboxMaxX, ic.bboxMaxY);
    std::fprintf(out, ",\"artifacts\":{\"markdown\":\"%s.md\",\"component_json\":\"%s_component.json\"}}\n",
                 ic.id.c_str(), ic.id.c_str());
  }
}

void writeCaseMarkdown(std::FILE *out, const InspectionCase &ic, const LabelComponent &comp,
                       const std::string &hypothesis)
{
  std::fprintf(out, "# Inspection %s\n\n## Why selected\n\n", ic.id.c_str());
  for (SelectionReason r : ic.reasons)
  {
    std::fprintf(out, "- %s\n", selectionReasonName(r));
  }
  std::fprintf(out, "\n## Entity\n\ncomponent %d\n\n## Local context\n\n", ic.componentId);
  std::fprintf(out, "Component size: %d faces\n", comp.faces);
  std::fprintf(out, "Touches domain frame: %s\n", boolStr(comp.touchesDomainFrame));
  std::fprintf(out, "Touches wall/pier: %s\n", boolStr(comp.touchesWall));
  std::fprintf(out, "One-face-wide: %s\n", boolStr(comp.oneFaceWide));
  std::fprintf(out, "Elongation: %.2f\n", comp.elongation);
  std::fprintf(out, "Bbox (grid): [%.0f,%.0f] [%.0f,%.0f]\n", comp.bboxMinX, comp.bboxMaxX, comp.bboxMinY,
               comp.bboxMaxY);
  std::fprintf(out, "\n## Question\n\nWhat seabed shape is this? "
                    "Classify by the dictionary: Bank / Channel / Slope / Wall / Unknown.\n");
  std::fprintf(out, "\n## Reveal — open ONLY after judging (P6.2)\n\n");
  std::fprintf(out, "Predicted label (geomorph): %s\nHypothesis: %s\n", featureName(ic.label), hypothesis.c_str());
}

void writeComponentJson(std::FILE *out, const LabelComponent &comp)
{
  std::fprintf(out, "{\n  \"component_id\": %d,\n  \"label\": \"%s\",\n  \"faces\": %d,\n", comp.id,
               featureName(comp.label), comp.faces);
  std::fprintf(out, "  \"bbox\": [%.3f, %.3f, %.3f, %.3f],\n", comp.bboxMinX, comp.bboxMinY, comp.bboxMaxX,
               comp.bboxMaxY);
  std::fprintf(out, "  \"touches_domain_frame\": %s,\n  \"touches_wall\": %s,\n", boolStr(comp.touchesDomainFrame),
               boolStr(comp.touchesWall));
  std::fprintf(out, "  \"one_face_wide\": %s,\n  \"elongation\": %.3f\n}\n", boolStr(comp.oneFaceWide),
               comp.elongation);
}

int writeInspectionPackage(const InspectionExportConfig &cfg, const std::vector<InspectionCase> &cases,
                           const std::vector<LabelComponent> &components)
{
  makeDirs(cfg.outDir);
  const std::string idx = cfg.outDir + "/inspection_cases.jsonl";
  if (std::FILE *f = std::fopen(idx.c_str(), "w"))
  {
    writeCasesJsonl(f, cases);
    std::fclose(f);
  }
  int written = 0;
  for (const InspectionCase &ic : cases)
  {
    if (ic.componentId < 0 || static_cast<std::size_t>(ic.componentId) >= components.size())
    {
      continue;
    }
    writeOneCaseFiles(cfg.outDir, ic, components[static_cast<std::size_t>(ic.componentId)], cfg.hypothesis);
    ++written;
  }
  return written;
}

} // namespace leadline
