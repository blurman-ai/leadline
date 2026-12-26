#include "cli/export_cmd.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "cli/cli_util.h"
#include "cli/commands.h"
#include "export/fgb_writer.h"
#include "export/geojson_writer.h"
#include "export/glb_writer.h"
#include "geomorph/confidence.h"
#include "params/param_schema.h"

namespace leadline::cli
{
namespace
{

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
  writeChannelAxesGeoJson(channels, built.channelAxes, chart.georef, provenance);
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
    mesh.evidence.push_back(v.evidence);
  }
  for (const PlaceConfidence &f : layer.faces)
  {
    mesh.faceConfidence.push_back(f.value);
    mesh.faceEvidence.push_back(f.evidence);
  }
}

bool writeGlb(const SurfaceBuild &built, const SparseChart &chart, const ConfidenceField &confidence,
              const OutputProvenance &provenance, const std::string &path)
{
  const Quantizer quant = quantizerFromChart(chart);
  GlbMesh mesh;
  const std::vector<Point> &vertices = built.tin.ct.mesh.vertices;
  mesh.xy.reserve(vertices.size());
  for (const Point &v : vertices)
    mesh.xy.push_back({quant.toWorldX(v.x), quant.toWorldY(v.y)});
  mesh.depth = built.tin.depth;
  setGlbConfidence(mesh, confidence.layer(built.tin, chart.land));
  for (std::size_t i = 0; i < vertices.size(); ++i)
    mesh.provenance.push_back(i < static_cast<std::size_t>(built.originalNodeCount) ? GlbProvenance::Original
                                                                                    : GlbProvenance::Inserted);
  for (const Triangle &t : built.tin.ct.mesh.triangles)
    mesh.triangles.push_back(
        {static_cast<std::uint32_t>(t.a), static_cast<std::uint32_t>(t.b), static_cast<std::uint32_t>(t.c)});
  mesh.georef = chartGeorefPayload(chart.georef);
  mesh.method = provenance.method;
  mesh.paramsHash = provenance.paramsHash;
  std::ofstream out(path);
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
  else
    return false;
  return true;
}

void printUsage()
{
  std::fprintf(stderr, "export: usage: export <chart> <out_prefix> [interval] [maxDepth] "
                       "[--format all|geojson|fgb|glb] [--surface <name>]\n");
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
  SurfaceParams params;
  params.densify.interval = options.interval;
  params.densify.maxDepth = options.maxDepth;
  SurfaceBuild built = buildSurface(chart, options.method, params);
  const ConfidenceField confidence(chart);
  const OutputProvenance provenance = params::makeOutputProvenance(options.method, params);
  if (wants(options, ExportFormat::GeoJson) && !writeGeoJson(built, chart, provenance, outPrefix))
    return 3;
  if (wants(options, ExportFormat::Fgb) && !writeFgb(built, chart, outPrefix + ".isobaths.fgb"))
    return 3;
  if (wants(options, ExportFormat::Glb) && !writeGlb(built, chart, confidence, provenance, outPrefix + ".surface.glb"))
    return 3;
  std::printf("export: %s (%zu isobath levels, %zu channel axes)\n", outPrefix.c_str(), built.isobaths.size(),
              built.channelAxes.size());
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
