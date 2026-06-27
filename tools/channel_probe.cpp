// Diagnostic 084(D): does the TIN surface dive into the synthetic channel, and WHY do transverse edges
// not orient along the channel. All on the TRUE channel axis (analytically known, ground truth).
//  (1) PROFILE ALONG AXIS — true channel bed vs naive(P1) vs geomorph. surplus = truth − surface.
//  (2) TRANSVERSE EDGES BEFORE/AFTER ddtSwap — how many cross the axis and hang above bottom; does swap change this.
//      (IMPORTANT: buildStage4Mesh does NOT apply ddtSwap — we measure pure Delaunay and run swap ourselves.)
//  (3) WHY NOT SWAPPED — for each high transverse edge: is the quad convex (can it be flipped)
//      and where would the ALTERNATIVE diagonal (r,s) go — also bridges above? Then no swap is needed: the quad
//      lacks a bottom vertex, both diagonals hang above channel → needs insertion (083), not swap.
// LOGIC/MEASUREMENT only; pipeline untouched. Paired with ddt_truth.cpp (diagonal adequacy).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/ddt.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

constexpr double kScale = 1000.0; // units/meter buildStage4Mesh for analytics (like ddt_truth)

double axisX(const SeabedParams &p, double y) { return p.channelX0 + p.channelAmp * std::sin(p.channelWave * y); }

// Third vertex (opposite edge he) of face.
int apexOf(const Dcel &d, int he)
{
  const int n2 = d.halfEdges[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].next)].next;
  return d.halfEdges[static_cast<std::size_t>(n2)].origin;
}

struct Cross
{
  double t, px, py, deficit; // fraction along, axis intersection point, truth−P1_edge (>0 = above bottom)
  bool crosses;
};

// Does edge (a,b) cross channel axis; if yes — point and "how much above bottom".
Cross crossAxis(const TinField &tin, const Quantizer &q, const SeabedParams &sp, int a, int b)
{
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  const double ax = q.toWorldX(V[static_cast<std::size_t>(a)].x), ay = q.toWorldY(V[static_cast<std::size_t>(a)].y);
  const double bx = q.toWorldX(V[static_cast<std::size_t>(b)].x), by = q.toWorldY(V[static_cast<std::size_t>(b)].y);
  const double sa = ax - axisX(sp, ay), sb = bx - axisX(sp, by);
  if ((sa > 0) == (sb > 0))
  {
    return Cross{0, 0, 0, 0, false};
  }
  const double t = sa / (sa - sb);
  const double px = ax + t * (bx - ax), py = ay + t * (by - ay);
  const double ze = tin.depth[static_cast<std::size_t>(a)] +
                    t * (tin.depth[static_cast<std::size_t>(b)] - tin.depth[static_cast<std::size_t>(a)]);
  return Cross{t, px, py, seabedDepth(sp, px, py) - ze, true};
}

struct XCount
{
  int crossing, high1, high3;
  double worst, wx, wy;
};

// How many interior edges cross axis and hang above bottom (deficit). Rebuilds DCEL for current TIN.
XCount countTransverse(const TinField &tin, const Quantizer &q, const SeabedParams &sp)
{
  const Dcel d = buildDcel(tin.ct);
  XCount r{0, 0, 0, 0, 0, 0};
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &e = d.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const Cross c = crossAxis(tin, q, sp, e.origin, halfEdgeDest(d, he));
    if (!c.crosses)
    {
      continue;
    }
    ++r.crossing;
    if (c.deficit > 1.0)
    {
      ++r.high1;
    }
    if (c.deficit > 3.0)
    {
      ++r.high3;
    }
    if (c.deficit > r.worst)
    {
      r.worst = c.deficit;
      r.wx = c.px;
      r.wy = c.py;
    }
  }
  return r;
}

void report(const char *lbl, const XCount &x)
{
  std::printf("  %-16s cross axis=%-4d  above bottom >1m=%-4d >3m=%-3d  worst=%.2f m @ (%.0f,%.0f)\n", lbl, x.crossing,
              x.high1, x.high3, x.worst, x.wx, x.wy);
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const SeabedParams sp{};
  const TruthField truth = sampleSeabed(sp, spec);
  const Stage4Mesh m = buildStage4Mesh(truth);
  const WallField wf = buildWallField(m.dcel, m.tin);

  // (1) Profile along axis.
  double sumN = 0.0, sumG = 0.0, maxN = 0.0, maxG = 0.0, worstY = 0.0;
  int n = 0, hint = 0;
  std::printf("(1) PROFILE ALONG AXIS (depth m, + down). surplus = truth − surface (>0 = bridge above)\n");
  for (double y = 20.0; y <= 980.0; y += 20.0)
  {
    const double ax = axisX(sp, y), zt = seabedDepth(sp, ax, y);
    const Point q = m.quant.toGrid(ax, y);
    const int f = locateFace(m.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    const double sN = zt - baryDepth(m.tin, f, q), sG = zt - geomorphDepthAt(m, wf, f, q);
    sumN += sN;
    sumG += sG;
    if (sN > maxN)
    {
      maxN = sN;
      worstY = y;
    }
    maxG = std::max(maxG, sG);
    ++n;
  }
  std::printf("  naive:    surplus mean=%.2f m  max=%.2f m @ y=%.0f\n", sumN / n, maxN, worstY);
  std::printf("  geomorph: surplus mean=%.2f m  max=%.2f m\n\n", sumG / n, maxG);

  // (2) Transverse edges BEFORE and AFTER ddtSwap (swap NOT in pipeline — we run it ourselves).
  std::printf("(2) TRANSVERSE EDGES BEFORE/AFTER ddtSwap (buildStage4Mesh gives pure Delaunay):\n");
  report("Delaunay (baseline)", countTransverse(m.tin, m.quant, sp));
  report("ddt minGain=0.01", countTransverse(ddtSwap(m.tin, kScale, 0.01).tin, m.quant, sp));
  report("ddt minGain=0", countTransverse(ddtSwap(m.tin, kScale, 0.0).tin, m.quant, sp));
  report("ddt mg=0 aw=0.1", countTransverse(ddtSwap(m.tin, kScale, 0.0, 0.1).tin, m.quant, sp));

  // (3) WHY not swapped: classify high transverse edges of pure Delaunay. To avoid wishful thinking, for EACH
  // we check if swap@mg=0 really removes it (membership in edge set).
  const Dcel d = buildDcel(m.tin.ct);
  const std::vector<Point> &V = m.tin.ct.mesh.vertices;
  const TinField swapped = ddtSwap(m.tin, kScale, 0.0, 0.1).tin; // most aggressive swap
  std::set<std::pair<int, int>> swE;
  for (const Triangle &t : swapped.ct.mesh.triangles)
  {
    for (auto pr : {std::pair<int, int>{t.a, t.b}, {t.b, t.c}, {t.c, t.a}})
    {
      swE.insert({std::min(pr.first, pr.second), std::max(pr.first, pr.second)});
    }
  }
  int nonConvex = 0, bothBridge = 0, altAlongButKept = 0, actuallyFlipped = 0;
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &e = d.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const int p = e.origin, qd = halfEdgeDest(d, he);
    const Cross cur = crossAxis(m.tin, m.quant, sp, p, qd);
    if (!cur.crosses || cur.deficit <= 1.0)
    {
      continue; // only interested in high transverse
    }
    if (!swE.count({std::min(p, qd), std::max(p, qd)}))
    {
      ++actuallyFlipped; // swap@mg=0 did remove it
      continue;
    }
    const int r = apexOf(d, he), s = apexOf(d, e.twin);
    const int o1 =
        orient2d(V[static_cast<std::size_t>(r)], V[static_cast<std::size_t>(s)], V[static_cast<std::size_t>(p)]);
    const int o2 =
        orient2d(V[static_cast<std::size_t>(r)], V[static_cast<std::size_t>(s)], V[static_cast<std::size_t>(qd)]);
    if (!(o1 != 0 && o2 != 0 && (o1 > 0) != (o2 > 0)))
    {
      ++nonConvex; // quad non-convex — flip impossible in principle
      continue;
    }
    const Cross alt = crossAxis(m.tin, m.quant, sp, r, s); // alternative diagonal
    if (alt.crosses && alt.deficit > 1.0)
    {
      ++bothBridge; // both diagonals bridge high — no swap possible, need bottom vertex
    }
    else
    {
      ++altAlongButKept; // alt. diagonal along axis EXISTS, but ABN did NOT choose it (even mg=0) — ABN blind here
    }
  }
  std::printf("\n(3) WHY high transverse edges (deficit>1m) do NOT swap along channel "
              "(swap@mg=0,aw=0.1 — most aggressive):\n");
  std::printf("  swap DID remove it:                           %d\n", actuallyFlipped);
  std::printf("  quad NON-CONVEX (flip impossible):            %d\n", nonConvex);
  std::printf("  both diagonals bridge (NO bottom vertex):    %d  <- unsolvable by swap, needs insertion 083\n",
              bothBridge);
  std::printf("  alt. along axis EXISTS, but ABN did not pick: %d  <- ABN(smoothness) blind to channel without bottom "
              "point, not \"threshold high\"\n",
              altAlongButKept);
  return 0;
}
