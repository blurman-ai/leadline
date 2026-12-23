#include "geomorph/water_junction.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <utility>

#include "geomorph/ring_topology.h"

namespace leadline
{

namespace
{

Point endOf(const WaterMesh &mesh, int he) { return mesh.origin(mesh.at(he).next); }

double chordLength(const OpenWater &w, int he) { return w.metric->distance(w.mesh->origin(he), endOf(*w.mesh, he)); }

bool isOpen(const OpenWater &w, int he) { return he >= 0 && (*w.open)[static_cast<std::size_t>(he)] != 0; }

double faceArea(const OpenWater &w, int face)
{
  const std::vector<Point> corners{w.mesh->origin(3 * face), w.mesh->origin(3 * face + 1),
                                   w.mesh->origin(3 * face + 2)};
  return 0.5 * static_cast<double>(ringTwiceArea(corners)) * w.metric->x * w.metric->y;
}

// Where the water behind one side of a triangle leads: over the triangles of `rest` to `side`, the first side of a
// reach or of a branching triangle, seen from there; -1 if it leads to neither.
struct Lead
{
  int side = -1;
  std::vector<int> rest;
};

class JunctionSearch
{
public:
  JunctionSearch(const OpenWater &water, const std::vector<ReachPlace> &reaches)
      : water_(water), reaches_(reaches), owner_(water.mesh->water.size(), -1), group_(owner_.size(), -1)
  {
    for (std::size_t r = 0; r < reaches.size(); ++r)
    {
      std::for_each(reaches[r].faces.begin(), reaches[r].faces.end(),
                    [&](int face) { owner_[static_cast<std::size_t>(face)] = static_cast<int>(r); });
    }
  }

  std::vector<ReachJunction> run()
  {
    collectBranches();
    growGroups();
    std::vector<ReachJunction> out;
    for (const std::vector<int> &faces : groupedFaces())
    {
      out.push_back(describe(faces));
    }
    appendDirectContacts(out);
    return out;
  }

private:
  struct Branch
  {
    int face = -1;
    std::vector<Lead> leads; // one per side
  };

  [[nodiscard]] int ownerOf(int he) const { return owner_[static_cast<std::size_t>(he / 3)]; }

  [[nodiscard]] bool isBranch(int face) const
  {
    return owner_[static_cast<std::size_t>(face)] < 0 && isOpen(water_, 3 * face) && isOpen(water_, 3 * face + 1) &&
           isOpen(water_, 3 * face + 2);
  }

  [[nodiscard]] bool endsAt(int he) const
  {
    const ReachPlace &place = reaches_[static_cast<std::size_t>(ownerOf(he))];
    return he == place.nearSide || he == place.farSide;
  }

  // Follow the water outward from side `he`. What lies on the way is a piece without a reach of its own; measured
  // against the narrower of its two ends it must be too short for one.
  [[nodiscard]] Lead follow(int he) const
  {
    Lead lead;
    double length = 0.0;
    const double from = chordLength(water_, he);
    for (int side = water_.mesh->at(he).twin; isOpen(water_, side);)
    {
      if (ownerOf(side) >= 0 || isBranch(side / 3))
      {
        const bool near = length <= water_.minElongation * std::min(from, chordLength(water_, side));
        return near ? Lead{side, std::move(lead.rest)} : Lead{};
      }
      const int out = onward(side);
      if (out < 0)
      {
        break;
      }
      length += 2.0 * faceArea(water_, side / 3) / (chordLength(water_, side) + chordLength(water_, out));
      lead.rest.push_back(side / 3);
      side = water_.mesh->at(out).twin;
    }
    return {};
  }

  [[nodiscard]] int onward(int side) const
  {
    const int first = 3 * (side / 3);
    for (int he = first; he < first + 3; ++he)
    {
      if (he != side && isOpen(water_, he))
      {
        return he;
      }
    }
    return -1;
  }

  void collectBranches()
  {
    for (int face = 0; face < static_cast<int>(owner_.size()); ++face)
    {
      if (water_.mesh->water[static_cast<std::size_t>(face)] && isBranch(face))
      {
        branches_.push_back({face, {follow(3 * face), follow(3 * face + 1), follow(3 * face + 2)}});
      }
    }
  }

  [[nodiscard]] bool settled(const Lead &lead) const
  {
    return lead.side >= 0 && (ownerOf(lead.side) >= 0 || group_[static_cast<std::size_t>(lead.side / 3)] >= 0);
  }

  void growGroups()
  {
    for (bool grown = true; grown;)
    {
      grown = false;
      for (const Branch &b : branches_)
      {
        int &group = group_[static_cast<std::size_t>(b.face)];
        const auto count = std::count_if(b.leads.begin(), b.leads.end(), [&](const Lead &l) { return settled(l); });
        if (group < 0 && count >= 2)
        {
          group = b.face;
          grown = true;
        }
      }
    }
  }

  int root(int face)
  {
    while (group_[static_cast<std::size_t>(face)] != face)
    {
      face = group_[static_cast<std::size_t>(face)];
    }
    return face;
  }

  // Triangles of each junction: branches joined where one leads to the other, with the pieces between them.
  std::vector<std::vector<int>> groupedFaces()
  {
    const auto joins = [&](const Lead &l)
    { return l.side >= 0 && ownerOf(l.side) < 0 && group_[static_cast<std::size_t>(l.side / 3)] >= 0; };
    std::vector<const Branch *> grouped;
    for (const Branch &b : branches_)
    {
      if (group_[static_cast<std::size_t>(b.face)] >= 0)
      {
        grouped.push_back(&b);
        std::for_each(b.leads.begin(), b.leads.end(),
                      [&](const Lead &l) { joins(l) ? join(b.face, l.side / 3) : void(); });
      }
    }
    std::vector<std::vector<int>> faces(owner_.size());
    for (const Branch *b : grouped)
    {
      std::vector<int> &own = faces[static_cast<std::size_t>(root(b->face))];
      own.push_back(b->face);
      std::for_each(b->leads.begin(), b->leads.end(), [&](const Lead &l)
                    { settled(l) ? void(own.insert(own.end(), l.rest.begin(), l.rest.end())) : void(); });
    }
    faces.erase(std::remove_if(faces.begin(), faces.end(), [](const std::vector<int> &f) { return f.empty(); }),
                faces.end());
    return faces;
  }

  void join(int a, int b) { group_[static_cast<std::size_t>(std::max(root(a), root(b)))] = std::min(root(a), root(b)); }

  [[nodiscard]] ReachJunction::End endAt(int side) const
  {
    const int owner = ownerOf(side);
    const int reach = owner >= 0 ? reaches_[static_cast<std::size_t>(owner)].reach : -1;
    return {reach, water_.mesh->origin(side), endOf(*water_.mesh, side)};
  }

  // Sides of the triangles with none of the others behind them; `faces` is sorted.
  [[nodiscard]] std::vector<int> borderOf(const std::vector<int> &faces) const
  {
    std::vector<int> out;
    for (const int face : faces)
    {
      for (int he = 3 * face; he < 3 * face + 3; ++he)
      {
        const int twin = water_.mesh->at(he).twin;
        if (water_.mesh->isShore(he) || twin < 0 || !std::binary_search(faces.begin(), faces.end(), twin / 3))
        {
          out.push_back(he);
        }
      }
    }
    return out;
  }

  ReachJunction describe(std::vector<int> faces)
  {
    std::sort(faces.begin(), faces.end());
    faces.erase(std::unique(faces.begin(), faces.end()), faces.end());
    const std::vector<int> border = borderOf(faces);
    ReachJunction out;
    trace(border, out);
    skipCoves(out.ring);
    for (const int he : border)
    {
      if (isOpen(water_, he))
      {
        const int twin = water_.mesh->at(he).twin;
        const bool met = twin >= 0 && ownerOf(twin) >= 0;
        out.ends.push_back(met ? endAt(twin)
                               : ReachJunction::End{-1, water_.mesh->origin(he), endOf(*water_.mesh, he)});
      }
    }
    return out;
  }

  // Land attached at one vertex pinches the border, which then passes that vertex twice. The part between the two
  // visits holds no reach end, so it is a cove beside the junction and is left out.
  static void skipCoves(std::vector<WaterReach::Edge> &ring)
  {
    const auto isEnd = [](const WaterReach::Edge &e) { return e.shore == WaterReach::kClosure; };
    std::rotate(ring.begin(), std::find_if(ring.begin(), ring.end(), isEnd), ring.end());
    std::vector<WaterReach::Edge> out;
    for (const WaterReach::Edge &edge : ring)
    {
      const auto seen = std::find_if(out.begin(), out.end(), [&](const auto &e) { return e.from == edge.from; });
      if (std::none_of(seen, out.end(), isEnd))
      {
        out.erase(seen, out.end());
      }
      out.push_back(edge);
    }
    ring = std::move(out);
  }

  // The outer border, counter-clockwise. A border that also runs around an island has a second loop; it is smaller.
  void trace(const std::vector<int> &border, ReachJunction &out) const
  {
    std::vector<char> done(border.size(), 0);
    const auto place = [&](int he)
    { return static_cast<std::size_t>(std::lower_bound(border.begin(), border.end(), he) - border.begin()); };
    double largest = 0.0;
    for (std::size_t first = 0; first < border.size(); ++first)
    {
      std::vector<WaterReach::Edge> loop;
      std::vector<Point> points;
      for (std::size_t at = first; !done[at]; at = place(following(border[at], border)))
      {
        done[at] = 1;
        points.push_back(water_.mesh->origin(border[at]));
        appendBank(water_, border[at], loop);
      }
      const double area = static_cast<double>(ringTwiceArea(points));
      if (area > largest)
      {
        largest = area;
        out.ring = std::move(loop);
      }
    }
  }

  [[nodiscard]] int following(int he, const std::vector<int> &border) const
  {
    int next = water_.mesh->at(he).next;
    while (!std::binary_search(border.begin(), border.end(), next))
    {
      next = water_.mesh->at(water_.mesh->at(next).twin).next;
    }
    return next;
  }

  // An end that leads straight to another reach: to its end, or to a side mouth in its bank.
  void appendDirectContacts(std::vector<ReachJunction> &out)
  {
    for (std::size_t r = 0; r < reaches_.size(); ++r)
    {
      for (const int side : {reaches_[r].nearSide, reaches_[r].farSide})
      {
        const Lead lead = side >= 0 ? follow(side) : Lead{};
        if (lead.side < 0 || ownerOf(lead.side) < 0 || (endsAt(lead.side) && lead.side < side))
        {
          continue;
        }
        ReachJunction met;
        if (!lead.rest.empty())
        {
          met = describe(lead.rest);
        }
        else
        {
          met.ends = {endAt(side), endAt(lead.side)};
        }
        out.push_back(std::move(met));
      }
    }
  }

  const OpenWater &water_;
  const std::vector<ReachPlace> &reaches_;
  std::vector<int> owner_; // per triangle: index into reaches_, or -1
  std::vector<int> group_; // per triangle: a branching triangle of the same junction, or -1
  std::vector<Branch> branches_;
};

} // namespace

void appendBank(const OpenWater &water, int he, std::vector<WaterReach::Edge> &out)
{
  const WaterMesh &mesh = *water.mesh;
  if (mesh.isShore(he) || isOpen(water, he))
  {
    out.push_back({mesh.origin(he), mesh.shore[static_cast<std::size_t>(he)]});
    return;
  }
  const int end = mesh.stationOf[static_cast<std::size_t>(mesh.at(he).next)];
  for (int at = mesh.stationOf[static_cast<std::size_t>(he)]; at != end;)
  {
    const WaterMesh::Station &station = mesh.stations[static_cast<std::size_t>(at)];
    out.push_back({mesh.origin(station.side), mesh.shore[static_cast<std::size_t>(station.side)]});
    at = station.next;
  }
}

std::vector<ReachJunction> findJunctions(const OpenWater &water, const std::vector<ReachPlace> &reaches)
{
  return JunctionSearch(water, reaches).run();
}

} // namespace leadline
