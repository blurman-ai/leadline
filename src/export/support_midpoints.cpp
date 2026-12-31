#include "export/support_midpoints.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <set>
#include <utility>

#include "geomorph/confidence.h"

namespace leadline
{

namespace
{

using Edge = std::pair<int, int>; // the lower vertex first

struct Part
{
  std::array<int, 3> v;
  int face;             // of the surface
  double centre = -1.0; // the support there, where the layer has it already
};

Edge edgeOf(const Part &p, int k) { return std::minmax({p.v[k], p.v[(k + 1) % 3]}); }

// Cuts `p` at its marked edges, the one with the lowest midpoint first, down to parts without a marked edge.
void split(const Part &p, const std::map<Edge, int> &marked, std::vector<Part> &out)
{
  int side = -1;
  int mid = 0;
  for (int k = 0; k < 3; ++k)
  {
    const auto it = marked.find(edgeOf(p, k));
    if (it != marked.end() && (side < 0 || it->second < mid))
    {
      side = k;
      mid = it->second;
    }
  }
  if (side < 0)
  {
    out.push_back(p);
    return;
  }
  const int opposite = p.v[(side + 2) % 3];
  split({{p.v[side], mid, opposite}, p.face}, marked, out);
  split({{mid, p.v[(side + 1) % 3], opposite}, p.face}, marked, out);
}

class Halving
{
public:
  // The steepest fall of exp(-(d / W)^2) is sqrt(2 / e) / W: on an edge no longer than shortM_ the line cannot be
  // further off than the tolerance.
  Halving(const ConfidenceField &field, const TinField &tin, const ConfidenceLayer &layer)
      : field_(field), tin_(tin),
        shortM_(2.0 * kSupportTolerance * field.referenceWidthM() * std::sqrt(std::exp(1.0) / 2.0))
  {
    for (std::size_t i = 0; i < layer.vertices.size(); ++i)
    {
      const Point &p = tin.ct.mesh.vertices[i];
      at_.push_back({static_cast<double>(p.x), static_cast<double>(p.y)});
      support_.push_back(layer.vertices[i].support);
    }
    for (std::size_t f = 0; f < layer.faces.size(); ++f)
    {
      const Triangle &t = tin.ct.mesh.triangles[f];
      if (layer.faces[f].evidence != EvidenceClass::Land)
        keepLong({{t.a, t.b, t.c}, static_cast<int>(f), layer.faces[f].support});
    }
  }

  std::vector<SupportMidpoint> run()
  {
    while (!parts_.empty())
      halve();
    return std::move(out_);
  }

private:
  [[nodiscard]] double lengthM(const Edge &e) const { return field_.distanceM(at_[e.first], at_[e.second]); }

  [[nodiscard]] Edge longest(const Part &p) const
  {
    const std::array<Edge, 3> edges{edgeOf(p, 0), edgeOf(p, 1), edgeOf(p, 2)};
    return *std::max_element(edges.begin(), edges.end(),
                             [&](const Edge &a, const Edge &b) { return lengthM(a) < lengthM(b); });
  }

  void keepLong(const Part &p)
  {
    if (lengthM(longest(p)) > shortM_)
      parts_.push_back(p);
  }

  // Whether the support at a place no further than `reachM` from each of the vertices is `line` within the tolerance in
  // any case: over that way the distance to the data changes by no more than the way itself. Spares nine places of ten.
  template <std::size_t N>
  [[nodiscard]] bool holdsAnyway(const std::array<int, N> &vertices, double reachM, double line) const
  {
    double nearest = std::numeric_limits<double>::infinity();
    double farthest = 0.0;
    for (const int v : vertices)
    {
      const double d = field_.referenceWidthM() * std::sqrt(-std::log(std::min(support_[v], 1.0)));
      nearest = std::min(nearest, d);
      farthest = std::max(farthest, d);
    }
    return field_.support(std::max(farthest - reachM, 0.0)) - line <= kSupportTolerance &&
           line - field_.support(nearest + reachM) <= kSupportTolerance;
  }

  [[nodiscard]] double lineAt(const Edge &e) const { return (support_[e.first] + support_[e.second]) / 2.0; }

  [[nodiscard]] std::set<Edge> doubtfulEdges() const
  {
    std::set<Edge> out;
    for (const Part &p : parts_)
      for (int k = 0; k < 3; ++k)
      {
        const Edge e = edgeOf(p, k);
        if (lengthM(e) > shortM_ && !holdsAnyway<2>({e.first, e.second}, lengthM(e) / 2.0, lineAt(e)))
          out.insert(e);
      }
    return out;
  }

  // The support halfway along the edges, the greater one of the two sides, as at the vertices.
  [[nodiscard]] std::map<Edge, double> supportHalfway(const std::set<Edge> &edges) const
  {
    std::map<Edge, double> out;
    for (const Part &p : parts_)
      for (int k = 0; k < 3; ++k)
      {
        const Edge e = edgeOf(p, k);
        if (edges.count(e) == 0)
          continue;
        double &s = out.try_emplace(e, 0.0).first->second;
        s = std::max(s, field_.supportAt(tin_, p.face, middle(e)));
      }
    return out;
  }

  [[nodiscard]] std::array<double, 2> middle(const Edge &e) const
  {
    return {(at_[e.first][0] + at_[e.second][0]) / 2.0, (at_[e.first][1] + at_[e.second][1]) / 2.0};
  }

  [[nodiscard]] bool centreIsOff(const Part &p) const
  {
    std::array<double, 2> centre{0.0, 0.0};
    double plane = 0.0;
    for (const int v : p.v)
    {
      centre[0] += at_[v][0] / 3.0;
      centre[1] += at_[v][1] / 3.0;
      plane += support_[v] / 3.0;
    }
    // The centre is two thirds of a median away from a vertex, and no median is longer than the longest edge.
    if (p.centre < 0.0 && holdsAnyway(p.v, 2.0 / 3.0 * lengthM(longest(p)), plane))
      return false;
    const double there = p.centre < 0.0 ? field_.supportAt(tin_, p.face, centre) : p.centre;
    return std::abs(there - plane) > kSupportTolerance;
  }

  [[nodiscard]] bool lineHolds(const Edge &e, const std::map<Edge, double> &halfway) const
  {
    const auto it = halfway.find(e);
    return it == halfway.end() || std::abs(it->second - lineAt(e)) <= kSupportTolerance;
  }

  // Of a part that is off anywhere the longest edge is halved, never the one that is off: else a flat part keeps its
  // longest edge for ever while the other two are cut to nothing (Rivara 1984). The longest of all come first.
  [[nodiscard]] std::vector<Edge> edgesToHalve() const
  {
    const std::map<Edge, double> halfway = supportHalfway(doubtfulEdges());
    std::set<Edge> chosen;
    for (const Part &p : parts_)
      if (!lineHolds(edgeOf(p, 0), halfway) || !lineHolds(edgeOf(p, 1), halfway) || !lineHolds(edgeOf(p, 2), halfway) ||
          centreIsOff(p))
        chosen.insert(longest(p));
    std::vector<Edge> out(chosen.begin(), chosen.end());
    std::stable_sort(out.begin(), out.end(), [&](const Edge &a, const Edge &b) { return lengthM(a) > lengthM(b); });
    return out;
  }

  // One round. A part that is not cut is right as it is and is not looked at again.
  void halve()
  {
    const std::vector<Edge> edges = edgesToHalve();
    const std::map<Edge, double> halfway = supportHalfway({edges.begin(), edges.end()});
    std::map<Edge, int> marked;
    for (const Edge &e : edges)
    {
      marked[e] = static_cast<int>(at_.size());
      at_.push_back(middle(e));
      support_.push_back(halfway.at(e));
      out_.push_back({e.first, e.second, support_.back()});
    }
    std::vector<Part> cut;
    for (const Part &p : std::exchange(parts_, {}))
    {
      cut.clear();
      split(p, marked, cut);
      if (cut.size() > 1)
        std::for_each(cut.begin(), cut.end(), [&](const Part &part) { keepLong(part); });
    }
  }

  const ConfidenceField &field_;
  const TinField &tin_;
  double shortM_;
  std::vector<std::array<double, 2>> at_; // on the grid of the chart
  std::vector<double> support_;
  std::vector<Part> parts_;
  std::vector<SupportMidpoint> out_;
};

} // namespace

std::vector<SupportMidpoint> supportMidpoints(const ConfidenceField &field, const TinField &tin,
                                              const ConfidenceLayer &layer)
{
  return Halving(field, tin, layer).run();
}

} // namespace leadline
