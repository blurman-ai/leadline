#include "validate/geometry_snapshot.h"

#include <algorithm>
#include <cmath>

namespace leadline
{

namespace
{

[[nodiscard]] bool pointOutsideBox(const Point &p, const LocalityBox &box)
{
  return static_cast<double>(p.x) < box.minX || static_cast<double>(p.x) > box.maxX ||
         static_cast<double>(p.y) < box.minY || static_cast<double>(p.y) > box.maxY;
}

// True if any moved or created vertex falls outside the expected box.
[[nodiscard]] bool anyOutsideLocality(const MeshSnapshot &after, const MeshDiff &diff, const LocalityBox &box)
{
  for (int idx : diff.movedSourceVertices)
  {
    if (static_cast<std::size_t>(idx) < after.vertices.size() &&
        pointOutsideBox(after.vertices[static_cast<std::size_t>(idx)], box))
    {
      return true;
    }
  }
  for (int idx : diff.createdVertices)
  {
    if (static_cast<std::size_t>(idx) < after.vertices.size() &&
        pointOutsideBox(after.vertices[static_cast<std::size_t>(idx)], box))
    {
      return true;
    }
  }
  return false;
}

} // namespace

MeshSnapshot captureSnapshot(const TinField &tin)
{
  MeshSnapshot snapshot;
  snapshot.vertices = tin.ct.mesh.vertices;
  snapshot.depths = tin.depth;
  return snapshot;
}

MeshDiff diffSnapshots(const MeshSnapshot &before, const MeshSnapshot &after, const LocalityBox *expected)
{
  MeshDiff diff;
  const std::size_t originalCount = before.vertices.size();
  const std::size_t afterCount = after.vertices.size();

  // Moved source vertices: original index whose coords changed (CONSTRAINT #2 violation).
  for (std::size_t i = 0; i < originalCount && i < afterCount; ++i)
  {
    if (after.vertices[i] != before.vertices[i])
    {
      diff.movedSourceVertices.push_back(static_cast<int>(i));
    }
  }

  // Created vertices: appended indices [originalCount, afterCount).
  for (std::size_t i = originalCount; i < afterCount; ++i)
  {
    diff.createdVertices.push_back(static_cast<int>(i));
  }

  // Max depth change over shared (original) vertices.
  for (std::size_t i = 0; i < originalCount && i < before.depths.size() && i < after.depths.size(); ++i)
  {
    diff.maxZDelta = std::max(diff.maxZDelta, std::abs(after.depths[i] - before.depths[i]));
  }

  if (expected != nullptr)
  {
    diff.outsideLocality = anyOutsideLocality(after, diff, *expected);
  }
  return diff;
}

void writeMeshDiff(std::FILE *out, const MeshDiff &diff)
{
  std::fprintf(out, "movedSourceVertices: %zu\n", diff.movedSourceVertices.size());
  for (int idx : diff.movedSourceVertices)
  {
    std::fprintf(out, "  vertex %d\n", idx);
  }
  std::fprintf(out, "createdVertices: %zu\n", diff.createdVertices.size());
  if (!diff.createdVertices.empty())
  {
    std::fprintf(out, "  [%d .. %d]\n", diff.createdVertices.front(), diff.createdVertices.back());
  }
  std::fprintf(out, "maxZDelta: %.9g\n", diff.maxZDelta);
  std::fprintf(out, "outsideLocality: %s\n", diff.outsideLocality ? "true (VIOLATION)" : "false");
}

} // namespace leadline
