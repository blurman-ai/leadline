#include "export/gallery_export.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "debug/probe.h"
#include "export/classifier_scene.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "geomorph/chart_forms.h"
#include "interpolate/sample.h"
#include "io_util.h"
#include "stage4.h"
#include "truth_field.h"

namespace leadline
{

namespace
{

constexpr int kProfileSamples = 200; // profile divisions A->B (golden + JS must match)

// Cell name = basename without extension (US5NY1CM.chart -> US5NY1CM).
std::string cellName(const std::string &p)
{
  const std::size_t s = p.find_last_of('/');
  const std::string base = (s == std::string::npos) ? p : p.substr(s + 1);
  const std::size_t d = base.find_last_of('.');
  return (d == std::string::npos) ? base : base.substr(0, d);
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
  const ViewerData data = buildViewerData(mesh, classifyChart(mesh.tin, chart), TruthField{GridSpec{}}, {}, probe);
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
