// RESIDUE of slivers AFTER cluster-refinement (077): why do ~3.5k spanning-slivers survive on dense chart?
// Classify EACH remaining spanning-sliver (min-angle < 10°, depth span > eps) of final mesh:
//   - PINNED: sharp apex (apex = min-angle vertex) on CONSTRAINED edge → we do NOT touch them by design
//             (author's rule "pinned to contour do not touch" — no bloat cascade);
//   - FREE:   apex is free → genuine algorithm residue.
// Discriminator "real steep slope vs near-flat artifact" — MAGNITUDE of depth span across sliver
// (span). FREE-slivers with large span between two contours = real steep slope; with micro-span = artifact.
// INSTRUMENT (ungated), core geometry untouched — replicates buildInsertDemo path (collapse→iter→CDT).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/sliver.h"
#include "preprocess/contour_collapse.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kMinAngleDeg = 10.0;
constexpr double kSpanEps = 1e-3;

double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x), uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x), vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

// Index of face vertex with smallest angle (sharp apex = apex).
int apexVertex(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  const double aa = angleAt(a, b, c), ab = angleAt(b, c, a), ac = angleAt(c, a, b);
  if (aa <= ab && aa <= ac)
  {
    return t.a;
  }
  return (ab <= ac) ? t.b : t.c;
}

std::vector<bool> fixedMask(const CdtInput &in)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &c : in.constraints)
  {
    mask[static_cast<std::size_t>(c.u)] = true;
    mask[static_cast<std::size_t>(c.v)] = true;
  }
  return mask;
}

double triSpan(const Triangle &t, const std::vector<double> &d)
{
  const double da = d[static_cast<std::size_t>(t.a)], db = d[static_cast<std::size_t>(t.b)];
  const double dc = d[static_cast<std::size_t>(t.c)];
  return std::max({da, db, dc}) - std::min({da, db, dc});
}

double triMinAngle(const Triangle &t, const Triangulation &m)
{
  const Point &a = m.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = m.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = m.vertices[static_cast<std::size_t>(t.c)];
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

// Histogram of depth span (m): <0.5 (near-flat artifacts) .. >5 (steep slope).
struct SpanBuckets
{
  int lt05 = 0, b05_2 = 0, b2_5 = 0, gt5 = 0;
  void add(double s)
  {
    if (s < 0.5)
    {
      ++lt05;
    }
    else if (s < 2.0)
    {
      ++b05_2;
    }
    else if (s < 5.0)
    {
      ++b2_5;
    }
    else
    {
      ++gt5;
    }
  }
};

struct Residue
{
  int pinned = 0;       // apex on fixed edge → by design do not touch
  int freeAllFixed = 0; // apex is free, but ALL 3 vertices on contour → inter-contour gap
  int freeInterior = 0; // apex is free, there is non-fixed vertex
  SpanBuckets freeSpan; // distribution of span across FREE-slivers (slope reality)
};

Residue classify(const Triangulation &m, const CdtInput &in)
{
  const std::vector<bool> fixed = fixedMask(in);
  Residue r;
  for (const Triangle &t : m.triangles)
  {
    if (triMinAngle(t, m) >= kMinAngleDeg || triSpan(t, in.depth) <= kSpanEps)
    {
      continue;
    }
    if (fixed[static_cast<std::size_t>(apexVertex(t, m))])
    {
      ++r.pinned;
      continue;
    }
    const bool allFixed = fixed[static_cast<std::size_t>(t.a)] && fixed[static_cast<std::size_t>(t.b)] &&
                          fixed[static_cast<std::size_t>(t.c)];
    (allFixed ? r.freeAllFixed : r.freeInterior) += 1;
    r.freeSpan.add(triSpan(t, in.depth));
  }
  return r;
}

void report(const std::string &name, const Residue &r)
{
  const int total = r.pinned + r.freeAllFixed + r.freeInterior;
  const int freeTot = r.freeAllFixed + r.freeInterior;
  std::printf("%-10s spanning-residue=%d | PINNED(apex on contour)=%d  FREE=%d "
              "[all3-on-contour=%d interior=%d]\n",
              name.c_str(), total, r.pinned, freeTot, r.freeAllFixed, r.freeInterior);
  std::printf("           FREE by depth span: <0.5m=%d  0.5-2m=%d  2-5m=%d  >5m=%d\n", r.freeSpan.lt05,
              r.freeSpan.b05_2, r.freeSpan.b2_5, r.freeSpan.gt5);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_residue <chart> [chart...]\n");
    return 2;
  }
  for (int i = 1; i < argc; ++i)
  {
    try
    {
      const SparseChart chart = readChart(argv[i]);
      CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
      ConstrainedTriangulation baseCT = delaunayConstrained(in.nodes, in.constraints);
      resolveWallNodeDepth(buildDcel(baseCT), in);
      CdtInput aug = refineSliverClustersIter(in, kMinAngleDeg, 30.0, 0.05, 12);
      ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
      resolveWallNodeDepth(buildDcel(afterCT), aug);
      std::string name(argv[i]);
      name = name.substr(name.find_last_of('/') + 1);
      report(name, classify(afterCT.mesh, aug));
    }
    catch (const std::exception &e)
    {
      std::fprintf(stderr, "%s: %s\n", argv[i], e.what());
    }
  }
  return 0;
}
