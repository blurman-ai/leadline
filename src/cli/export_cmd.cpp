#include "cli/export_cmd.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "cli/cli_util.h"
#include "cli/commands.h"
#include "cli/enc_export.h"
#include "depare_contour.h"
#include "export/fgb_writer.h"
#include "export/geojson_writer.h"
#include "export/glb_writer.h"
#include "export/quay_skin.h"
#include "geomorph/confidence.h"
#include "interpolate/curved_tin.h"
#include "land_mask.h"
#include "params/param_schema.h"

namespace leadline::cli
{
namespace
{

using PointKey = std::pair<std::int64_t, std::int64_t>;

void notePoint(std::set<PointKey> &points, const Point &p) { points.emplace(p.x, p.y); }

std::set<PointKey> sourcePoints(const SparseChart &chart)
{
  std::set<PointKey> out;
  for (const Sounding &s : chart.soundings)
    notePoint(out, s.pos);
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (!s.restored)
      {
        notePoint(out, s.a);
        notePoint(out, s.b);
      }
  for (const Wall &w : chart.walls)
    for (const Point &p : w.line)
      notePoint(out, p);
  return out;
}

std::set<PointKey> restoredOnlyPoints(const SparseChart &chart)
{
  std::set<PointKey> out;
  const auto note = [&out](const Segment &s)
  {
    out.emplace(s.a.x, s.a.y);
    out.emplace(s.b.x, s.b.y);
  };
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (s.restored)
        note(s);
  const DepareRestoration restoration = restoreDepareIsobaths(chart);
  for (const Contour &c : restoration.contours)
    for (const Segment &s : c.segments)
      note(s);
  for (const PointKey &p : sourcePoints(chart))
    out.erase(p);
  return out;
}

bool wants(const ExportOptions &options, ExportFormat format)
{
  return options.format == ExportFormat::All || options.format == format;
}

bool writeGeoJson(const SurfaceBuild &built, const SparseChart &chart, const OutputProvenance &provenance,
                  const std::string &prefix)
{
  const Quantizer quant = quantizerFromChart(chart);
  std::ofstream isobaths(prefix + ".isobaths.geojson");
  if (!isobaths)
    return false;
  writeIsobathGeoJson(isobaths, built.isobaths, quant, chart.georef, provenance);
  std::ofstream channels(prefix + ".channels.geojson");
  if (!channels)
    return false;
  writeChannelAxesGeoJson(channels, built.forms.axes, chart.georef, provenance);
  return static_cast<bool>(isobaths) && static_cast<bool>(channels);
}

bool writeFgb(const SurfaceBuild &built, const SparseChart &chart, const std::string &path)
{
  const Quantizer quant = quantizerFromChart(chart);
  std::vector<FgbIsoline> lines;
  for (const IsoLevel &level : built.isobaths)
  {
    for (const IsoSeg &seg : level.segs)
    {
      if (!seg.hasConfidence)
      {
        std::fprintf(stderr, "export: isobath segment at level %g carries no confidence\n", level.level);
        return false;
      }
      FgbIsoline line;
      line.level = level.level;
      line.synthetic = true;
      line.confidence = seg.meanConfidence;
      line.minConfidence = seg.minConfidence;
      line.evidence = evidenceName(seg.evidence);
      line.parts.push_back({{gridToWorldX(quant, seg.ax), gridToWorldY(quant, seg.ay)},
                            {gridToWorldX(quant, seg.bx), gridToWorldY(quant, seg.by)}});
      lines.push_back(std::move(line));
    }
  }
  std::ofstream out(path);
  if (!out)
    return false;
  writeFlatGeobufIsolines(lines, out, chartGeorefPayload(chart.georef));
  return static_cast<bool>(out);
}

void setGlbConfidence(GlbMesh &mesh, const ConfidenceLayer &layer)
{
  for (const PlaceConfidence &v : layer.vertices)
  {
    mesh.confidence.push_back(v.value);
    mesh.support.push_back(v.support);
    mesh.evidence.push_back(v.evidence);
  }
  for (const PlaceConfidence &f : layer.faces)
  {
    mesh.faceConfidence.push_back(f.value);
    mesh.faceEvidence.push_back(f.evidence);
  }
}

std::vector<GlbProvenance> meshProvenance(const TinField &tin, int originalNodeCount, const SparseChart &chart)
{
  const std::vector<Point> &vertices = tin.ct.mesh.vertices;
  const std::set<PointKey> restoredOnly = restoredOnlyPoints(chart);
  std::vector<GlbProvenance> out;
  out.reserve(vertices.size());
  for (std::size_t i = 0; i < vertices.size(); ++i)
  {
    const bool original = i < static_cast<std::size_t>(originalNodeCount);
    const bool restored = original && restoredOnly.count({vertices[i].x, vertices[i].y}) != 0;
    out.push_back(!original ? GlbProvenance::Inserted : (restored ? GlbProvenance::Restored : GlbProvenance::Original));
  }
  return out;
}

struct GlbWriteInput
{
  const SurfaceBuild &built;
  const SparseChart &chart;
  const ConfidenceField &confidence;
  const OutputProvenance &provenance;
  const std::string &path;
  std::size_t unknownQuaySides;
};

std::size_t reportUnknownQuaySides(const TinField &tin)
{
  const auto count = static_cast<std::size_t>(std::count_if(
      tin.quayPanels.begin(), tin.quayPanels.end(), [&](const QuayPanel &side) { return unknownQuaySide(tin, side); }));
  if (count != 0)
    std::fprintf(stderr, "export: depth unavailable for %zu quay sides\n", count);
  return count;
}

bool writeGlb(const GlbWriteInput &input)
{
  const SurfaceBuild &built = input.built;
  const SparseChart &chart = input.chart;
  const Quantizer quant = quantizerFromChart(chart);
  GlbMesh mesh;
  mesh.unknownQuaySides = input.unknownQuaySides;
  TinField tin = drawTin(built.tin, {.undrawn = &built.landMask}).tin;
  addQuaySkin(tin);
  const std::vector<Point> &vertices = tin.ct.mesh.vertices;
  mesh.xy.reserve(vertices.size());
  for (const Point &v : vertices)
    mesh.xy.push_back({quant.toWorldX(v.x), quant.toWorldY(v.y)});
  mesh.depth = tin.depth;
  setGlbConfidence(mesh, input.confidence.layer(tin, chart.land));
  mesh.provenance = meshProvenance(tin, built.originalNodeCount, chart);
  for (const Triangle &t : tin.ct.mesh.triangles)
    mesh.triangles.push_back(
        {static_cast<std::uint32_t>(t.a), static_cast<std::uint32_t>(t.b), static_cast<std::uint32_t>(t.c)});
  mesh.georef = chartGeorefPayload(chart.georef);
  mesh.method = input.provenance.method;
  mesh.paramsHash = input.provenance.paramsHash;
  std::ofstream out(input.path);
  if (!out)
    return false;
  writeGlbMesh(mesh, out);
  return static_cast<bool>(out);
}

bool parseFormat(const char *text, ExportFormat &format)
{
  if (std::strcmp(text, "all") == 0)
    format = ExportFormat::All;
  else if (std::strcmp(text, "geojson") == 0)
    format = ExportFormat::GeoJson;
  else if (std::strcmp(text, "fgb") == 0)
    format = ExportFormat::Fgb;
  else if (std::strcmp(text, "glb") == 0)
    format = ExportFormat::Glb;
  else if (std::strcmp(text, "s101") == 0)
    format = ExportFormat::S101;
  else if (std::strcmp(text, "s57") == 0)
    format = ExportFormat::S57;
  else
    return false;
  return true;
}

void printUsage()
{
  std::fprintf(stderr, "export: usage: export <chart> <out_prefix> [interval] [maxDepth] "
                       "[--format all|geojson|fgb|glb|s101|s57] [--surface <name>]\n");
}

bool parseNamedOption(int argc, char **argv, int &i, ExportOptions &options)
{
  if (i + 1 >= argc)
    return false;
  const std::string arg = argv[i];
  if (arg == "--format")
    return parseFormat(argv[++i], options.format);
  const SurfaceMethodInfo *info = findSurfaceMethod(argv[++i]);
  if (info == nullptr)
    return false;
  options.method = info->method;
  return true;
}

bool parseExportPositional(const char *text, int &positional, ExportOptions &options)
{
  if (positional == 0)
  {
    if (!parseDouble(text, options.interval))
      return false;
    ++positional;
    return true;
  }
  if (positional == 1)
  {
    if (!parseDouble(text, options.maxDepth))
      return false;
    ++positional;
    return true;
  }
  return false;
}

bool parseExportArgs(int argc, char **argv, ExportOptions &options)
{
  int positional = 0;
  for (int i = 4; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--format" || arg == "--surface")
    {
      if (!parseNamedOption(argc, argv, i, options))
        return false;
    }
    else if (!arg.empty() && arg[0] == '-')
    {
      return false;
    }
    else if (!parseExportPositional(argv[i], positional, options))
    {
      return false;
    }
  }
  return true;
}

} // namespace

int runExport(const SparseChart &chart, const std::string &outPrefix, const ExportOptions &options)
{
  const bool enc = options.format == ExportFormat::S101 || options.format == ExportFormat::S57;
  if (enc && !chart.georef.present)
  {
    std::fprintf(stderr, "ENC export: chart has no GEOREF; convert the source ENC with enc_to_chart.py\n");
    return 3;
  }
  SurfaceParams params;
  params.densify.interval = options.interval;
  params.densify.maxDepth = options.maxDepth;
  SurfaceBuild built = buildSurface(chart, options.method, params);
  if (enc)
    return exportEnc(chart, built.isobaths, outPrefix, options.format);
  const std::size_t unknown = reportUnknownQuaySides(built.tin);
  const ConfidenceField confidence(chart);
  const OutputProvenance provenance = params::makeOutputProvenance(options.method, params);
  if (wants(options, ExportFormat::GeoJson) && !writeGeoJson(built, chart, provenance, outPrefix))
    return 3;
  if (wants(options, ExportFormat::Fgb) && !writeFgb(built, chart, outPrefix + ".isobaths.fgb"))
    return 3;
  if (wants(options, ExportFormat::Glb) &&
      !writeGlb(GlbWriteInput{built, chart, confidence, provenance, outPrefix + ".surface.glb", unknown}))
    return 3;
  std::printf("export: %s (%zu isobath levels, %zu channel axes)\n", outPrefix.c_str(), built.isobaths.size(),
              built.forms.axes.size());
  return 0;
}

int cmdExport(int argc, char **argv)
{
  if (argc < 4)
  {
    printUsage();
    return 2;
  }
  ExportOptions options;
  if (!parseExportArgs(argc, argv, options))
  {
    printUsage();
    return 2;
  }
  return runExport(readChart(argv[2]), argv[3], options);
}

} // namespace leadline::cli
