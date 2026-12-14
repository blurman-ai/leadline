#include "validate/label_components.h"

#include <algorithm>
#include <queue>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

// BFS to find all faces in a connected component with the same label. Two faces are in the same
// component iff DCEL-adjacent AND same label; adjacency uses neighborFace(), which returns -1 across
// chart walls and the hull boundary, so components correctly stop there.
void bfsComponent(int startFace, const Dcel &dcel, const std::vector<BathyFeature> &faceLabels,
                  std::vector<bool> &visited, std::vector<int> &component)
{
  const BathyFeature targetLabel = faceLabels[startFace];
  std::queue<int> q;
  q.push(startFace);
  visited[startFace] = true;
  component.push_back(startFace);

  while (!q.empty())
  {
    const int f = q.front();
    q.pop();

    // Three half-edges of face f are 3f, 3f+1, 3f+2.
    for (int i = 0; i < 3; ++i)
    {
      const int nb = neighborFace(dcel, 3 * f + i);
      if (nb >= 0 && !visited[nb] && faceLabels[nb] == targetLabel)
      {
        visited[nb] = true;
        component.push_back(nb);
        q.push(nb);
      }
    }
  }
}

// True if any half-edge of any face in the component satisfies pred.
template <typename Pred> [[nodiscard]] bool anyHalfEdge(const Dcel &dcel, const std::vector<int> &component, Pred pred)
{
  for (int f : component)
  {
    for (int i = 0; i < 3; ++i)
    {
      const int he = 3 * f + i;
      if (he < static_cast<int>(dcel.halfEdges.size()) && pred(dcel.halfEdges[static_cast<std::size_t>(he)]))
      {
        return true;
      }
    }
  }
  return false;
}

// Check if the component has a boundary half-edge (domain frame).
[[nodiscard]] bool hasBoundaryEdge(const Dcel &dcel, const std::vector<int> &component)
{
  return anyHalfEdge(dcel, component, [](const HalfEdge &e) { return e.twin < 0; });
}

// Check if the component touches a chart wall/pier. Only the `wall` flag counts: `constrained` marks
// every source contour/coastline edge (ubiquitous), so it would make this true almost everywhere and
// useless as a "near a wall/pier" signal.
[[nodiscard]] bool hasWallEdge(const Dcel &dcel, const std::vector<int> &component)
{
  return anyHalfEdge(dcel, component, [](const HalfEdge &e) { return e.wall; });
}

// Fill the bbox and elongation of lc from the component's face vertex coordinates (grid units).
void fillBbox(const TinField &tin, const std::vector<int> &component, LabelComponent &lc)
{
  lc.bboxMinX = lc.bboxMinY = 1e30;
  lc.bboxMaxX = lc.bboxMaxY = -1e30;

  for (int f : component)
  {
    const Triangle &tri = tin.ct.mesh.triangles[f];
    const int vertices[] = {tri.a, tri.b, tri.c};
    for (int vi = 0; vi < 3; ++vi)
    {
      const Point &p = tin.ct.mesh.vertices[vertices[vi]];
      lc.bboxMinX = std::min(lc.bboxMinX, static_cast<double>(p.x));
      lc.bboxMinY = std::min(lc.bboxMinY, static_cast<double>(p.y));
      lc.bboxMaxX = std::max(lc.bboxMaxX, static_cast<double>(p.x));
      lc.bboxMaxY = std::max(lc.bboxMaxY, static_cast<double>(p.y));
    }
  }

  const double minExt = std::min(lc.bboxMaxX - lc.bboxMinX, lc.bboxMaxY - lc.bboxMinY);
  const double maxExt = std::max(lc.bboxMaxX - lc.bboxMinX, lc.bboxMaxY - lc.bboxMinY);
  // Guard divide-by-zero: degenerate (zero-extent) bbox has ill-defined elongation -> 1.0.
  lc.elongation = (minExt > 1e-10) ? maxExt / minExt : 1.0;
}

// Build the LabelComponent for one connected face set; the caller assigns id.
[[nodiscard]] LabelComponent makeComponent(const TinField &tin, const Dcel &dcel,
                                           const std::vector<BathyFeature> &faceLabels,
                                           const std::vector<int> &component)
{
  LabelComponent lc;
  lc.label = faceLabels[component[0]]; // all faces in the component share the label
  lc.faces = static_cast<int>(component.size());
  lc.oneFaceWide = (lc.faces == 1);
  fillBbox(tin, component, lc);
  lc.touchesDomainFrame = hasBoundaryEdge(dcel, component);
  lc.touchesWall = hasWallEdge(dcel, component);
  return lc;
}

} // namespace

std::vector<LabelComponent> computeLabelComponents(const TinField &tin, const Dcel &dcel,
                                                   const std::vector<BathyFeature> &faceLabels)
{
  const int numFaces = static_cast<int>(tin.ct.mesh.triangles.size());

  // Sanity check: faceLabels must match face count.
  if (static_cast<int>(faceLabels.size()) != numFaces)
  {
    return std::vector<LabelComponent>{};
  }

  std::vector<bool> visited(numFaces, false);
  std::vector<LabelComponent> components;

  // Iterate faces in ascending order (deterministic traversal).
  for (int f = 0; f < numFaces; ++f)
  {
    if (visited[f])
    {
      continue;
    }

    // Start a new component from this unvisited face.
    std::vector<int> component;
    bfsComponent(f, dcel, faceLabels, visited, component);

    LabelComponent lc = makeComponent(tin, dcel, faceLabels, component);
    lc.id = static_cast<int>(components.size());
    components.push_back(lc);
  }

  return components;
}

LabelComponent componentAt(const TinField &tin, const Dcel &dcel, const std::vector<BathyFeature> &faceLabels, int face)
{
  const int numFaces = static_cast<int>(tin.ct.mesh.triangles.size());
  if (face < 0 || face >= numFaces || static_cast<int>(faceLabels.size()) != numFaces)
  {
    return LabelComponent{};
  }
  std::vector<bool> visited(static_cast<std::size_t>(numFaces), false);
  std::vector<int> component;
  bfsComponent(face, dcel, faceLabels, visited, component);
  LabelComponent lc = makeComponent(tin, dcel, faceLabels, component);
  lc.id = face; // ad-hoc: identify the component by its query face, not a global index
  return lc;
}

} // namespace leadline
