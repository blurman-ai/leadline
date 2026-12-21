#include "routing/route.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <queue>
#include <utility>
#include <vector>

#include "dcel_ops.h"
#include "interpolate/sample.h"
#include "tin_face.h"

namespace leadline::routing
{
namespace
{

constexpr double kInf = std::numeric_limits<double>::infinity();

std::array<double, 2> faceCentroidWorld(const PassabilityField &field, int face)
{
  const Point c = centroid(faceTriangle(field.tin, face));
  return {field.quant.toWorldX(c.x), field.quant.toWorldY(c.y)};
}

bool passableFace(const PassabilityField &field, int face)
{
  if (face < 0 || face >= static_cast<int>(field.faces.size()))
    return false;
  if (face < static_cast<int>(field.landMask.size()) && field.landMask[static_cast<std::size_t>(face)])
    return false;
  return field.faces[static_cast<std::size_t>(face)].status != PassabilityStatus::NoGo;
}

// Dual-graph edge cost in world metres, discounted toward high-confidence Caution faces.
double edgeCost(const PassabilityField &field, int a, int b, double penalty)
{
  const std::array<double, 2> ca = faceCentroidWorld(field, a);
  const std::array<double, 2> cb = faceCentroidWorld(field, b);
  const double conf =
      0.5 * (field.faces[static_cast<std::size_t>(a)].confidence + field.faces[static_cast<std::size_t>(b)].confidence);
  return std::hypot(cb[0] - ca[0], cb[1] - ca[1]) * (1.0 + penalty * (1.0 - conf));
}

// Deterministic Dijkstra: the queue key is (distance, face), so equal distances pop the lower
// face index first and the result never depends on pointer or hash order.
struct RouteSearch
{
  const PassabilityField &field;
  double penalty;
  std::vector<double> dist;
  std::vector<int> prev;

  RouteSearch(const PassabilityField &f, double p)
      : field(f), penalty(p), dist(f.faces.size(), kInf), prev(f.faces.size(), -1)
  {
  }

  void run(int start, int goal)
  {
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    dist[static_cast<std::size_t>(start)] = 0.0;
    queue.push({0.0, start});
    while (!queue.empty())
    {
      const Entry top = queue.top();
      queue.pop();
      const int f = top.second;
      if (top.first > dist[static_cast<std::size_t>(f)])
        continue;
      if (f == goal)
        return;
      relax(f, queue);
    }
  }

  template <typename Queue> void relax(int f, Queue &queue)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int nb = neighborFace(field.dcel, 3 * f + k);
      if (!passableFace(field, nb))
        continue;
      const double nd = dist[static_cast<std::size_t>(f)] + edgeCost(field, f, nb, penalty);
      if (nd < dist[static_cast<std::size_t>(nb)])
      {
        dist[static_cast<std::size_t>(nb)] = nd;
        prev[static_cast<std::size_t>(nb)] = f;
        queue.push({nd, nb});
      }
    }
  }

  [[nodiscard]] std::vector<int> path(int start, int goal) const
  {
    std::vector<int> out;
    for (int f = goal; f >= 0; f = (f == start ? -1 : prev[static_cast<std::size_t>(f)]))
      out.push_back(f);
    if (out.empty() || out.back() != start)
      return {};
    return {out.rbegin(), out.rend()};
  }
};

void appendFace(const PassabilityField &field, int face, RouteResult &out)
{
  out.faces.push_back(face);
  out.pointsM.push_back(faceCentroidWorld(field, face));
  out.clearanceM.push_back(field.faces[static_cast<std::size_t>(face)].clearanceM);
  out.confidence.push_back(field.faces[static_cast<std::size_t>(face)].confidence);
}

} // namespace

RouteResult planRoute(const PassabilityField &field, const RouteParams &params, const RouteRequest &request)
{
  RouteResult out;
  const int start = locateFace(field.dcel, field.quant.toGrid(request.startX, request.startY), 0);
  const int goal = locateFace(field.dcel, field.quant.toGrid(request.goalX, request.goalY), 0);
  if (!passableFace(field, start) || !passableFace(field, goal))
    return out;
  const double penalty = field.mode == AppraisalMode::Advisory ? params.cautionPenalty : 0.0;
  RouteSearch search(field, penalty);
  search.run(start, goal);
  const std::vector<int> path = search.path(start, goal);
  if (path.empty())
    return out;
  for (const int face : path)
    appendFace(field, face, out);
  out.totalCost = search.dist[static_cast<std::size_t>(goal)];
  out.found = true;
  return out;
}

} // namespace leadline::routing
