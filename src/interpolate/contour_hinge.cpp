#include "interpolate/contour_hinge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <utility>

#include "cdt.h"
#include "geomorph/slope.h"

namespace leadline
{

namespace
{

using Edge = std::pair<int, int>;
using FacePair = std::array<int, 2>;

// P1 gradients of the two faces incident to a chart-contour edge, split by depth side (world m).
struct EdgeKink
{
  bool split = false; // one face shallower and one deeper than the contour
  double kink = 0.0;  // |g_shallow - g_deep|
  double shallowMag = 0.0;
  double deepMag = 0.0;
};

// Evidence of one constrained vertex over its contour edges that have a shallow and a deep face.
struct HingeEvidence
{
  int knownEdges = 0;
  int continuingEdges = 0;
  std::vector<double> kink;
  std::vector<double> shallow;
  std::vector<double> deep;
};

// Undirected edge -> its (up to) two incident faces. The map keeps the pass deterministic.
std::map<Edge, FacePair> incidentFaces(const Triangulation &mesh)
{
  std::map<Edge, FacePair> out;
  for (int f = 0; f < static_cast<int>(mesh.triangles.size()); ++f)
  {
    const Triangle &t = mesh.triangles[static_cast<std::size_t>(f)];
    for (const Edge &e : {Edge{t.a, t.b}, Edge{t.b, t.c}, Edge{t.c, t.a}})
    {
      FacePair &slot = out.try_emplace(std::minmax(e.first, e.second), FacePair{-1, -1}).first->second;
      (slot[0] < 0 ? slot[0] : slot[1]) = f;
    }
  }
  return out;
}

int edgeApex(const Triangle &t, int u, int v)
{
  if (t.a != u && t.a != v)
  {
    return t.a;
  }
  return (t.b != u && t.b != v) ? t.b : t.c;
}

// P1 gradient of one face in world metres: faceSlope is per grid unit, scaled per axis.
std::pair<double, double> worldGradient(const TinField &tin, int face, const Quantizer &q)
{
  const FaceSlope fs = faceSlope(tin, face);
  return {fs.dzdx * q.scaleX(), fs.dzdy * q.scaleY()};
}

// Whether the apex of `face` (the vertex opposite to the edge seg.u-seg.v) lies shallower than the contour.
bool apexShallower(const TinField &tin, int face, const ConstraintSegment &seg)
{
  const int apex = edgeApex(tin.ct.mesh.triangles[static_cast<std::size_t>(face)], seg.u, seg.v);
  return tin.depth[static_cast<std::size_t>(apex)] < tin.depth[static_cast<std::size_t>(seg.u)];
}

EdgeKink contourEdgeKink(const TinField &tin, const FacePair &faces, const ConstraintSegment &seg, const Quantizer &q)
{
  const bool shallow0 = apexShallower(tin, faces[0], seg);
  EdgeKink out;
  out.split = shallow0 != apexShallower(tin, faces[1], seg);
  if (!out.split)
  {
    return out;
  }
  const std::pair<double, double> g0 = worldGradient(tin, faces[0], q);
  const std::pair<double, double> g1 = worldGradient(tin, faces[1], q);
  const std::pair<double, double> gs = shallow0 ? g0 : g1;
  const std::pair<double, double> gd = shallow0 ? g1 : g0;
  out.shallowMag = std::hypot(gs.first, gs.second);
  out.deepMag = std::hypot(gd.first, gd.second);
  out.kink = std::hypot(gs.first - gd.first, gs.second - gd.second);
  return out;
}

bool continuesAcross(const EdgeKink &k, double ratio)
{
  const double scale = std::max(k.shallowMag, k.deepMag);
  return scale > 1e-12 && k.kink <= ratio * scale;
}

void recordEdge(HingeEvidence &e, const EdgeKink &k, bool continuing)
{
  ++e.knownEdges;
  e.continuingEdges += continuing ? 1 : 0;
  e.kink.push_back(k.kink);
  e.shallow.push_back(k.shallowMag);
  e.deep.push_back(k.deepMag);
}

// P1 kink of every underwater chart-contour edge with a face on each side, accumulated at its endpoints.
std::vector<HingeEvidence> contourKinkEvidence(const CdtInput &in, const TinField &baseTin, const Quantizer &q,
                                               double ratio)
{
  const std::map<Edge, FacePair> faces = incidentFaces(baseTin.ct.mesh);
  std::vector<HingeEvidence> ev(in.nodes.size());
  for (const ConstraintSegment &seg : baseTin.ct.constrained)
  {
    const auto it = faces.find(std::minmax(seg.u, seg.v));
    if (seg.wall || baseTin.depth[static_cast<std::size_t>(seg.u)] <= 0.0 || it == faces.end() || it->second[1] < 0)
    {
      continue;
    }
    const EdgeKink kink = contourEdgeKink(baseTin, it->second, seg, q);
    if (kink.split)
    {
      const bool continuing = continuesAcross(kink, ratio);
      recordEdge(ev[static_cast<std::size_t>(seg.u)], kink, continuing);
      recordEdge(ev[static_cast<std::size_t>(seg.v)], kink, continuing);
    }
  }
  return ev;
}

bool releasedVertex(const CdtInput &in, const HingeEvidence &e, std::size_t node)
{
  return e.knownEdges > 0 && e.continuingEdges > 0 && !in.wallNode[node];
}

} // namespace

std::vector<bool> constrainedVertexMask(const CdtInput &in, int origN)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (seg.u >= 0 && seg.u < origN)
      mask[static_cast<std::size_t>(seg.u)] = true;
    if (seg.v >= 0 && seg.v < origN)
      mask[static_cast<std::size_t>(seg.v)] = true;
  }
  return mask;
}

int countReleasedHinges(const std::vector<bool> &hinge, const CdtInput &in, int origN)
{
  const std::vector<bool> all = constrainedVertexMask(in, origN);
  int released = 0;
  for (std::size_t i = 0; i < all.size(); ++i)
  {
    released += (all[i] && !hinge[i]) ? 1 : 0;
  }
  return released;
}

std::vector<bool> contourHingeMask(const CdtInput &in, const TinField &baseTin, const Quantizer &q,
                                   const ContourHingeParams &params)
{
  std::vector<bool> mask = constrainedVertexMask(in, static_cast<int>(in.nodes.size()));
  if (!params.kinkRelease)
  {
    return mask;
  }
  const std::vector<HingeEvidence> ev = contourKinkEvidence(in, baseTin, q, params.kinkRatio);
  for (std::size_t i = 0; i < mask.size(); ++i)
  {
    mask[i] = mask[i] && !releasedVertex(in, ev[i], i);
  }
  return mask;
}

} // namespace leadline
