#include "routing/tide_window.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

#include "dcel_ops.h"
#include "interpolate/sample.h"

namespace leadline::routing
{
namespace
{

// Widest-path search: the queue key is (-depth of the shallowest face so far, face), ties go to the lower index.
struct DepthSearch
{
  const PassabilityField &field;
  RouteAcceptance acceptance;
  std::vector<double> least; // depth of the shallowest face on the best way here
  std::vector<int> prev;

  DepthSearch(const PassabilityField &f, RouteAcceptance a)
      : field(f), acceptance(a), least(f.faces.size(), -std::numeric_limits<double>::infinity()),
        prev(f.faces.size(), -1)
  {
  }

  [[nodiscard]] bool usable(int face) const
  {
    if (face < 0 || face >= static_cast<int>(field.faces.size()))
      return false;
    const FacePassability &f = field.faces[static_cast<std::size_t>(face)];
    return f.water && (acceptance == RouteAcceptance::GoOrCaution || f.confidence >= field.params.lowConfCutoff);
  }

  [[nodiscard]] double depth(int face) const { return field.faces[static_cast<std::size_t>(face)].effectiveDepthM; }

  bool run(int start, int goal)
  {
    using Entry = std::pair<double, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    least[static_cast<std::size_t>(start)] = depth(start);
    queue.push({-depth(start), start});
    while (!queue.empty())
    {
      const Entry top = queue.top();
      queue.pop();
      if (top.second == goal)
        return true;
      if (-top.first < least[static_cast<std::size_t>(top.second)])
        continue;
      widen(top.second, queue);
    }
    return false;
  }

  template <typename Queue> void widen(int f, Queue &queue)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int nb = neighborFace(field.dcel, 3 * f + k);
      if (!usable(nb))
        continue;
      const double through = std::min(least[static_cast<std::size_t>(f)], depth(nb));
      if (through <= least[static_cast<std::size_t>(nb)])
        continue;
      least[static_cast<std::size_t>(nb)] = through;
      prev[static_cast<std::size_t>(nb)] = f;
      queue.push({-through, nb});
    }
  }
};

// Time at which the chord between two samples stands at the level, rounded to a whole minute inside the window.
std::int64_t crossingUtc(const TideSample &a, const TideSample &b, double level)
{
  const double t = (level - a.heightM) / (b.heightM - a.heightM) * static_cast<double>(b.utcS - a.utcS) / 60.0;
  return a.utcS + 60 * static_cast<std::int64_t>(b.heightM > a.heightM ? std::ceil(t) : std::floor(t));
}

TideWindow openWindow(const TideCurve &curve, std::size_t i, double level)
{
  TideWindow w;
  w.cutAtStart = i == 0;
  w.openUtcS = i == 0 ? curve.samples[0].utcS : crossingUtc(curve.samples[i - 1], curve.samples[i], level);
  w.peakHeightM = -std::numeric_limits<double>::infinity();
  return w;
}

} // namespace

DeepestRoute deepestRoute(const PassabilityField &field, const RouteRequest &request, RouteAcceptance acceptance)
{
  DeepestRoute out;
  const int start = locateFace(field.dcel, field.quant.toGrid(request.startX, request.startY), 0);
  const int goal = locateFace(field.dcel, field.quant.toGrid(request.goalX, request.goalY), 0);
  DepthSearch search(field, acceptance);
  if (!search.usable(start) || !search.usable(goal))
  {
    out.reach = RouteReach::EndpointNotOnWater;
    return out;
  }
  if (!search.run(start, goal))
    return out;
  out.reach = RouteReach::Connected;
  out.levelNeededM = field.params.draftM + field.params.ukcMarginM - search.least[static_cast<std::size_t>(goal)];
  for (int f = goal; f >= 0; f = search.prev[static_cast<std::size_t>(f)])
    out.faces.push_back(f);
  std::reverse(out.faces.begin(), out.faces.end());
  out.shallowestFace = *std::min_element(out.faces.begin(), out.faces.end(),
                                         [&search](int a, int b) { return search.depth(a) < search.depth(b); });
  return out;
}

std::vector<TideWindow> tideWindows(const TideCurve &curve, double levelNeededM)
{
  std::vector<TideWindow> out;
  bool open = false;
  for (std::size_t i = 0; i < curve.samples.size(); ++i)
  {
    const TideSample &s = curve.samples[i];
    const bool above = s.heightM >= levelNeededM;
    if (above && !open)
      out.push_back(openWindow(curve, i, levelNeededM));
    if (!above && open)
      out.back().closeUtcS = crossingUtc(curve.samples[i - 1], s, levelNeededM);
    open = above;
    if (!above)
      continue;
    TideWindow &w = out.back();
    if (s.heightM > w.peakHeightM)
    {
      w.peakHeightM = s.heightM;
      w.peakUtcS = s.utcS;
      w.clearanceAtPeakM = s.heightM - levelNeededM;
    }
  }
  if (open)
  {
    out.back().closeUtcS = curve.samples.back().utcS;
    out.back().cutAtEnd = true;
  }
  return out;
}

} // namespace leadline::routing
