// #251 probe: print consolidated bank/pit/deep object records for a synthetic demo scene or a
// chart file. Detection logic is C++ (geomorph/landform_objects); this tool only formats.
//
//   landform_object_probe                 demo scene (one anchored bank, one anchored pit)
//   landform_object_probe --gate          demo scene + per-face/ring/anchor lines for the plot
//   landform_object_probe --chart FILE    objects of a sparse chart file
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "chart_reader.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "geomorph/landform_objects.h"
#include "geomorph/merge_tree.h"
#include "geomorph/skeleton.h"
#include "stage4.h"

using namespace leadline;

namespace
{

const char *kindName(LandformKind k)
{
  switch (k)
  {
  case LandformKind::Bank:
    return "Bank";
  case LandformKind::Pit:
    return "Pit";
  case LandformKind::DryingShoal:
    return "DryingShoal";
  case LandformKind::Island:
    return "Island";
  case LandformKind::Unknown:
    break;
  }
  return "Unknown";
}

const char *evidenceName(LandformEvidence e)
{
  switch (e)
  {
  case LandformEvidence::SourceExtremum:
    return "SourceExtremum";
  case LandformEvidence::ClosedContourContainment:
    return "ClosedContourContainment";
  case LandformEvidence::PartialContourOrFlatPocket:
    return "PartialContourOrFlatPocket";
  case LandformEvidence::GeometryOnly:
    return "GeometryOnly";
  case LandformEvidence::Insufficient:
    break;
  }
  return "Insufficient";
}

const char *stateName(LandformState s)
{
  switch (s)
  {
  case LandformState::Anchored:
    return "Anchored";
  case LandformState::Candidate:
    return "Candidate";
  case LandformState::Ambiguous:
    return "Ambiguous";
  case LandformState::Suppressed:
    break;
  }
  return "Suppressed";
}

void printNumber(double v)
{
  if (v != v)
  {
    std::printf("nan");
  }
  else
  {
    std::printf("%.3f", v);
  }
}

// Before/after audit: the four independent mechanisms as they exist today, then the consolidated
// records. Counts are per-face labels, lifts, stitched loops and persistent merge branches.
void printBaseline(const Stage4Mesh &mesh)
{
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  int pitFaces = 0;
  int bankFaces = 0;
  for (const int c : cls)
  {
    pitFaces += c == 1 ? 1 : 0;
    bankFaces += c == 2 ? 1 : 0;
  }
  const std::size_t lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart).size();
  const std::size_t loops = stitchLoops(mesh.chart).size();
  std::vector<double> fv(mesh.tin.ct.mesh.triangles.size(), 0.0);
  for (int f = 0; f < static_cast<int>(fv.size()); ++f)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    fv[static_cast<std::size_t>(f)] =
        (mesh.tin.depth[static_cast<std::size_t>(t.a)] + mesh.tin.depth[static_cast<std::size_t>(t.b)] +
         mesh.tin.depth[static_cast<std::size_t>(t.c)]) /
        3.0;
  }
  const auto mm = std::minmax_element(fv.begin(), fv.end());
  const double threshold = 0.05 * (*mm.second - *mm.first);
  int deep = 0;
  int shallow = 0;
  for (const FloodPolarity pol : {FloodPolarity::Deep, FloodPolarity::Shallow})
  {
    for (const FloodFeature &b : floodMergeTree(fv, mesh.dcel, pol))
    {
      if (!b.root && b.persistence > 0.0 && b.persistence >= threshold)
      {
        (pol == FloodPolarity::Deep ? deep : shallow) += 1;
      }
    }
  }
  std::printf(
      "# baseline: flatFaces pit=%d bank=%d; bankLifts=%zu; closedLoops=%zu; mergeBranches deep=%d shallow=%d\n",
      pitFaces, bankFaces, lifts, loops, deep, shallow);
}

void printObjects(const LandformObjectSet &set, bool gate)
{
  std::printf("# objects=%zu bank=%d pit=%d drying=%d island=%d unknown=%d anchored=%d candidate=%d "
              "ambiguous=%d suppressed=%d weakPockets=%d weakBranches=%d weakSoundings=%zu\n",
              set.objects.size(), set.banks, set.pits, set.dryingShoals, set.islands, set.unknown, set.anchored,
              set.candidates, set.ambiguous, set.suppressed, set.weakPockets, set.weakBranches,
              set.weakSoundings.size());
  for (std::size_t i = 0; i < set.objects.size(); ++i)
  {
    const LandformObject &o = set.objects[i];
    std::printf("OBJECT %zu kind=%s evidence=%s state=%s seed=%lld,%lld level=", i, kindName(o.kind),
                evidenceName(o.evidence), stateName(o.state), static_cast<long long>(o.seed.x),
                static_cast<long long>(o.seed.y));
    printNumber(o.level);
    std::printf(" conf=");
    printNumber(o.confidence);
    std::printf(" amp=[");
    printNumber(o.ampMin);
    std::printf(",");
    printNumber(o.ampMax);
    std::printf("] extremum=%s ring=%zu faces=%zu pocket=%d loop=%d merge=%d sounding=%d wall=%d depare=%d\n",
                o.hasExtremum ? "yes" : "none", o.ring.size(), o.faces.size(), o.provenance.flatPocket,
                o.provenance.contourLoop, o.provenance.mergeBranch, o.provenance.sounding, o.wallAdjacent ? 1 : 0,
                o.provenance.depareProposed ? 1 : 0);
    if (!gate)
    {
      continue;
    }
    for (const Point &p : o.ring)
    {
      std::printf("RING %zu %lld %lld\n", i, static_cast<long long>(p.x), static_cast<long long>(p.y));
    }
    if (o.hasExtremum)
    {
      std::printf("ANCHOR %zu %lld %lld %.3f\n", i, static_cast<long long>(o.extremum.x),
                  static_cast<long long>(o.extremum.y), o.extremumDepth);
    }
  }
}

void printContours(const SparseChart &chart)
{
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      std::printf("CONTOUR %.3f %lld %lld %lld %lld\n", c.level, static_cast<long long>(s.a.x),
                  static_cast<long long>(s.a.y), static_cast<long long>(s.b.x), static_cast<long long>(s.b.y));
    }
  }
}

void printSoundings(const SparseChart &chart)
{
  for (const Sounding &s : chart.soundings)
  {
    std::printf("SOUNDING %lld %lld %.3f\n", static_cast<long long>(s.pos.x), static_cast<long long>(s.pos.y), s.depth);
  }
}

Contour squareRing(double level, std::int64_t cx, std::int64_t cy, std::int64_t half)
{
  Contour c;
  c.level = level;
  const Point a{cx - half, cy - half};
  const Point b{cx + half, cy - half};
  const Point d{cx + half, cy + half};
  const Point e{cx - half, cy + half};
  c.segments = {Segment{a, b}, Segment{b, d}, Segment{d, e}, Segment{e, a}};
  return c;
}

SparseChart demoScene()
{
  SparseChart chart;
  chart.contours = {squareRing(10.0, 400, 400, 300), squareRing(10.0, 1600, 400, 300)};
  chart.soundings = {Sounding{Point{400, 400}, 4.0}, Sounding{Point{1600, 400}, 16.0}};
  return chart;
}

int run(const SparseChart &chart, bool gate)
{
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const LandformObjectSet set = detectLandformObjects(mesh.tin, mesh.dcel, mesh.chart);
  std::printf("# landform_object_probe faces=%zu soundings=%zu\n", mesh.tin.ct.mesh.triangles.size(),
              chart.soundings.size());
  printBaseline(mesh);
  if (gate)
  {
    printContours(chart);
    printSoundings(chart);
  }
  printObjects(set, gate);
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  bool gate = false;
  const char *path = nullptr;
  for (int i = 1; i < argc; ++i)
  {
    if (std::strcmp(argv[i], "--gate") == 0)
    {
      gate = true;
    }
    else if (std::strcmp(argv[i], "--chart") == 0 && i + 1 < argc)
    {
      path = argv[++i];
    }
  }
  if (path != nullptr)
  {
    return run(readChart(path), gate);
  }
  return run(demoScene(), gate);
}
