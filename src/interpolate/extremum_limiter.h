#pragma once

#include <array>
#include <functional>
#include <vector>

namespace leadline
{

// What a vertex of the mesh is to the limiter (#267).
enum class LimiterRole : char
{
  Free,     // a computed depth
  Bed,      // a computed depth on the bed of a channel (#258), kept as it is
  Sounding, // a charted point
  Line      // a vertex of a charted line; the line says which side is deeper
};

struct LimiterEdge
{
  int u = 0;
  int v = 0;
  double w = 0.0; // positive
};

struct LimiterMesh
{
  std::vector<LimiterEdge> edges;              // every edge in the water, once
  std::vector<LimiterRole> role;               // by vertex
  std::vector<std::array<double, 2>> worldAt;  // by vertex, metres
  std::vector<char> closedLine;                // optional (#270): 1 for a Line vertex on a closed isobath (>0 m)
  std::vector<char> onFrame;                   // optional (#270): 1 for a vertex on the outer hull boundary
  std::vector<std::array<int, 3>> faces;       // optional (#270): water triangles for exact 2-colouring
  std::vector<std::pair<int, int>> levelEdges; // optional (#270): sorted unique constrained edges (min, max)
  std::vector<double> chartLevels;             // optional (#270): sorted unique chart contour depths > 0
};

struct LimiterStats
{
  int hollows = 0; // found before the first step
  int humps = 0;
  int rounds = 0;
  int movedNodes = 0;
  int outOfRounds = 0;              // extrema still there after the last round, whose waters then got the harmonic
  int closedRingHollows = 0;        // #270: deep hollows inside closed isobaths ramped L -> L + 0.1 m
  int closedRingNodes = 0;          // #270: free vertices moved inside those deep closed isobaths
  int closedRingShoals = 0;         // #270: shoal humps ramped L -> nextShallower + 0.1 m
  int closedRingShoalNodes = 0;     // #270: free vertices moved inside those shoal closed isobaths
  int closedRingContradictions = 0; // #270: rings whose 2-colouring hit a contradiction or open merge
  int closedRingNoNextLevel = 0;    // #270: shoal rings with no shallower chart contour level
  int ambiguousClosedRings = 0;     // #270: rings with no reachable off-level evidence
};

struct LimiterRun
{
  int mostRounds = 100; // the corpus needs 38
  // Brings depths into the bounds of the solve, an interval at every vertex; the surface to limit lies in them.
  std::function<void(std::vector<double> &)> bound;
  // #270: cap deep hollows inside closed isobaths with no sounding, bed, or deeper contour at ring level + ramp up to
  // closedRingStepM (0.1 m per IHO S-57 UOC §5.3 SOMF=10) toward the ring skeleton.
  bool limitClosedRingHollows = false;
  double closedRingStepM = 0.1;
};

// A hollow of the surface that no charted vertex lies in: free vertices joined by water no shallower than the vertex
// `rim`, where the first charted one comes in. A hump is the same upside down.
struct UnchartedExtremum
{
  std::vector<int> members;
  int top = -1;
  double excess = 0.0; // of the top past the rim, positive
  double sign = 1.0;   // 1 for a hollow, -1 for a hump
  bool inLine = false; // the first charted vertex is on a line: the chart itself says that it goes on past the level
};

// `sign` is 1 for hollows and -1 for humps. Depths are positive down.
[[nodiscard]] std::vector<UnchartedExtremum> unchartedExtrema(const LimiterMesh &mesh, const std::vector<double> &depth,
                                                              double sign);

// Takes the extrema that the chart does not have out of a surface. A spline of fourth order has no maximum principle
// and swings past its data; the harmonic function through the same data has one, with positive weights also on the mesh
// (Ciarlet & Raviart 1973), so its extrema are all charted. It says where extrema may be (Jacobson, Weinkauf & Sorkine
// 2012), and as in flux-corrected transport (Zalesak 1979) the surface is that function plus as much of the difference
// as brings no new extremum. Free vertices away from such an extremum keep their depth. An extremum within `tolerance`
// stays, and so does one inside a charted line. The harmonic function is brought into the bounds first, so every
// mixture lies in them too; a bound that makes an uncharted extremum itself yields there, for the levels around a
// vertex are those around its first guess. Where the rounds are not enough, the water between the charted vertices
// around gets the harmonic function whole.
LimiterStats limitUnchartedExtrema(const LimiterMesh &mesh, double tolerance, std::vector<double> &depth,
                                   const LimiterRun &run = {});

} // namespace leadline
