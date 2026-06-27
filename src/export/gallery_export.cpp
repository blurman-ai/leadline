#include "export/gallery_export.h"

#include <sys/stat.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "debug/probe.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "geomorph/feature_support.h"
#include "interpolate/sample.h"
#include "stage4.h"
#include "truth_field.h"

namespace leadline
{

namespace
{

constexpr int kProfileSamples = 200; // profile divisions A->B (golden + JS must match)

void makeDirs(const std::string &path)
{
  std::string acc;
  for (std::size_t i = 0; i < path.size(); ++i)
  {
    acc.push_back(path[i]);
    if ((path[i] == '/' || i + 1 == path.size()) && acc != "/" && !acc.empty())
    {
      mkdir(acc.c_str(), 0755);
    }
  }
}

// Cell name = basename without extension (US5NY1CM.chart -> US5NY1CM).
std::string cellName(const std::string &p)
{
  const std::size_t s = p.find_last_of('/');
  const std::string base = (s == std::string::npos) ? p : p.substr(s + 1);
  const std::size_t d = base.find_last_of('.');
  return (d == std::string::npos) ? base : base.substr(0, d);
}

// 8 classifier layers in fixed order (determinism). uncertain — muted shade.
enum ClsLayer
{
  kChannel,
  kChannelUnc,
  kRidge,
  kRidgeUnc,
  kBank,
  kPit,
  kSlope,
  kFlat,
  kClsCount
};

const char *clsName(int i)
{
  static const char *names[kClsCount] = {"classifier/Channel",
                                         "classifier/Channel (uncert.)",
                                         "classifier/Ridge",
                                         "classifier/Ridge (uncert.)",
                                         "classifier/Bank",
                                         "classifier/Pit",
                                         "classifier/Slope (background)",
                                         "classifier/Flat (background)"};
  return names[i];
}

const char *clsColor(int i)
{
  static const char *cols[kClsCount] = {"#1f78ff", "#7fa6d8", "#ff7a1a", "#d8a884",
                                        "#ffb300", "#2e6bff", "#6b7480", "#8fd3a8"};
  return cols[i];
}

// Layer index for face label accounting for support (Channel/Ridge unsupported -> uncertain). -1 = skip.
int clsLayerOf(BathyFeature label, bool supported)
{
  switch (label)
  {
  case BathyFeature::Channel:
    return supported ? kChannel : kChannelUnc;
  case BathyFeature::Ridge:
    return supported ? kRidge : kRidgeUnc;
  case BathyFeature::Bank:
    return kBank;
  case BathyFeature::Pit:
    return kPit;
  case BathyFeature::Slope:
    return kSlope;
  case BathyFeature::Flat:
    return kFlat;
  default:
    return -1; // Unknown/Wall — Wall already drawn by source (map/walls)
  }
}

void pushFace(std::vector<Vec3> &dst, const Stage4Mesh &mesh, int f)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (const int vi : {t.a, t.b, t.c})
  {
    dst.push_back({mesh.quant.toWorldX(v[static_cast<std::size_t>(vi)].x),
                   mesh.quant.toWorldY(v[static_cast<std::size_t>(vi)].y),
                   mesh.tin.depth[static_cast<std::size_t>(vi)]});
  }
}

// "Classifier" layer: TIN faces colored by label (#089) and split supported/uncertain
// (#103 featureSupported) — same support as in 2D map census/mapdump. Ground truth source — feature_support.
void emitClassifierScene(Probe &probe, const Stage4Mesh &mesh)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const Support sup = makeSupport(mesh, chartLevelsUnique(mesh.chart));
  std::array<std::vector<Vec3>, kClsCount> faces;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    const BathyFeature label = labels[static_cast<std::size_t>(f)];
    const int ly = clsLayerOf(label, featureSupported(mesh, f, sup));
    if (ly >= 0)
    {
      pushFace(faces[static_cast<std::size_t>(ly)], mesh, f);
    }
  }
  for (int i = 0; i < kClsCount; ++i)
  {
    if (!faces[static_cast<std::size_t>(i)].empty())
    {
      probe.addFaces(faces[static_cast<std::size_t>(i)], Attr{clsName(i), clsColor(i), 0, ""});
    }
  }
}

// Golden of vertical profile: TIN depth (P1 sampleDepth) along A->B — ground truth for JS display-
// surface sample (naive display == base TIN sampleDepth -> parity). Off-mesh points skipped (like JS).
void writeProfileGolden(const Stage4Mesh &mesh, const std::array<double, 4> &ab, const std::string &path)
{
  std::FILE *f = std::fopen(path.c_str(), "w");
  if (f == nullptr)
  {
    return;
  }
  std::fprintf(f, "A %.6f %.6f\nB %.6f %.6f\nN %d\ndist,depth,wx,wy\n", ab[0], ab[1], ab[2], ab[3], kProfileSamples);
  const double dx = ab[2] - ab[0];
  const double dy = ab[3] - ab[1];
  const double len = std::hypot(dx, dy);
  for (int i = 0; i <= kProfileSamples; ++i)
  {
    const double t = static_cast<double>(i) / kProfileSamples;
    const double wx = ab[0] + t * dx;
    const double wy = ab[1] + t * dy;
    const std::optional<double> z = sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(wx, wy), 0);
    if (z)
    {
      std::fprintf(f, "%.3f,%.4f,%.3f,%.3f\n", t * len, *z, wx, wy);
    }
  }
  std::fclose(f);
}

// Deterministic profile endpoints: diagonal of inner 60% bbox (center on mesh, corners may be off).
std::array<double, 4> profileEndpoints(const std::array<double, 6> &bbox)
{
  const double w = bbox[1] - bbox[0];
  const double h = bbox[3] - bbox[2];
  return {bbox[0] + 0.2 * w, bbox[2] + 0.2 * h, bbox[0] + 0.8 * w, bbox[2] + 0.8 * h};
}

// Assemble scene for one chart + golden profile; return face count (0 = skip/error).
int exportOne(const std::string &chartPath, const std::string &outDir, const std::string &cell, int minFaces)
{
  SparseChart chart;
  try
  {
    chart = readChart(chartPath);
  }
  catch (const std::exception &)
  {
    return 0;
  }
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const int faces = static_cast<int>(mesh.tin.ct.mesh.triangles.size());
  if (faces < minFaces)
  {
    return 0;
  }
  SceneProbe probe;
  const ViewerData data = buildViewerData(mesh, TruthField{GridSpec{}}, {}, probe);
  emitClassifierScene(probe, mesh);
  writeProbeJs(probe.scene(), outDir + "/gallery/" + cell + ".js", "window.LEADLINE_GALLERY[\"" + cell + "\"]");
  writeProfileGolden(mesh, profileEndpoints(data.bbox), outDir + "/gallery/" + cell + ".section.txt");
  return faces;
}

void writeManifest(const std::string &outDir, const std::vector<std::pair<std::string, int>> &cells)
{
  std::ofstream out(outDir + "/manifest.js");
  out << "window.LEADLINE_MANIFEST=[";
  for (std::size_t i = 0; i < cells.size(); ++i)
  {
    out << (i ? "," : "") << "{\"cell\":\"" << cells[i].first << "\",\"file\":\"gallery/" << cells[i].first
        << ".js\",\"section\":\"gallery/" << cells[i].first << ".section.txt\",\"faces\":" << cells[i].second << "}";
  }
  out << "];\n";
}

} // namespace

int exportGallery(const std::vector<std::string> &chartPaths, const std::string &outDir, int minFaces)
{
  makeDirs(outDir + "/gallery");
  std::vector<std::pair<std::string, int>> cells;
  int skipped = 0;
  for (const std::string &path : chartPaths)
  {
    const std::string cell = cellName(path);
    const int faces = exportOne(path, outDir, cell, minFaces);
    if (faces > 0)
    {
      cells.emplace_back(cell, faces);
      std::printf("gallery-export: %s (%d faces)\n", cell.c_str(), faces);
    }
    else
    {
      ++skipped;
    }
  }
  writeManifest(outDir, cells);
  std::printf("gallery-export: %zu charts -> %s/manifest.js (%d skipped: empty/unreadable/<%d faces)\n", cells.size(),
              outDir.c_str(), skipped, minFaces);
  return static_cast<int>(cells.size());
}

} // namespace leadline
