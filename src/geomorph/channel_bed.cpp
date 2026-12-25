#include "geomorph/channel_bed.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include "cdt.h"
#include "chart_reader.h"
#include "geomorph/charted_faces.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();

// Closed ring edge i runs from ring[i] to the next vertex.
std::vector<std::pair<Point, Point>> ringEdges(const std::vector<Point> &ring)
{
  std::vector<std::pair<Point, Point>> out;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    out.emplace_back(ring[i], ring[(i + 1) % ring.size()]);
  }
  return out;
}

AreaIndex insideOf(const std::vector<Point> &ring)
{
  std::vector<AreaIndex::Edge> boundary;
  for (const auto &[a, b] : ringEdges(ring))
  {
    boundary.push_back({a, b, 0});
  }
  return AreaIndex(boundary);
}

// Constrained triangulation of the ring alone; `first` gives the first ring index of every vertex.
struct RingMesh
{
  ConstrainedTriangulation ct;
  std::vector<int> first;
};

RingMesh triangulateRing(const std::vector<Point> &ring)
{
  RingMesh out;
  std::map<std::pair<std::int64_t, std::int64_t>, int> ids;
  std::vector<Point> points;
  std::vector<int> at;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const auto [it, fresh] = ids.emplace(std::make_pair(ring[i].x, ring[i].y), static_cast<int>(points.size()));
    if (fresh)
    {
      points.push_back(ring[i]);
      out.first.push_back(static_cast<int>(i));
    }
    at.push_back(it->second);
  }
  std::vector<ConstraintSegment> edges;
  for (std::size_t i = 0; i < at.size(); ++i)
  {
    const int next = at[(i + 1) % at.size()];
    if (at[i] != next)
    {
      edges.push_back({at[i], next, false});
    }
  }
  out.ct = delaunayConstrained(points, edges);
  return out;
}

// A clear line across the water from one bank to the other, as ring indices.
using Chord = std::pair<int, int>;

std::vector<Chord> chordsAcross(const IsobathPair &pair)
{
  const RingMesh ring = triangulateRing(pair.ring);
  const AreaIndex water = insideOf(pair.ring);
  const int far = static_cast<int>(pair.farEnd);
  const int count = static_cast<int>(pair.ring.size());
  std::set<Chord> found;
  const std::vector<Point> &v = ring.ct.mesh.vertices;
  for (const Triangle &t : ring.ct.mesh.triangles)
  {
    if (!water.holdsCentroid(v[t.a], v[t.b], v[t.c]))
    {
      continue;
    }
    for (const auto &[p, q] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const auto [a, b] = std::minmax(ring.first[static_cast<std::size_t>(p)], ring.first[static_cast<std::size_t>(q)]);
      if (a < far && b >= far && b - a != 1 && b - a != count - 1)
      {
        found.insert({a, b});
      }
    }
  }
  // The near bank runs away from the near end and the far bank comes back, so a - b grows along the channel.
  std::vector<Chord> out(found.begin(), found.end());
  std::sort(out.begin(), out.end(), [](const Chord &p, const Chord &q)
            { return std::make_tuple(p.first - p.second, p.first) < std::make_tuple(q.first - q.second, q.first); });
  return out;
}

// Midpoint of a chord and the width of the channel there.
struct Midpoint
{
  Point at;
  double width = 0.0;
};

std::vector<Midpoint> midpointsOf(const IsobathPair &pair)
{
  std::vector<Midpoint> out;
  for (const auto &[a, b] : chordsAcross(pair))
  {
    const Point p = pair.ring[static_cast<std::size_t>(a)];
    const Point q = pair.ring[static_cast<std::size_t>(b)];
    const Point m{(p.x + q.x) / 2, (p.y + q.y) / 2};
    if (out.empty() || out.back().at != m)
    {
      out.push_back({m, dist(p, q)});
    }
  }
  return out;
}

// From every midpoint to the farthest one within half a width that the walls do not hide.
std::vector<Point> middleLine(const IsobathPair &pair)
{
  const std::vector<Midpoint> middle = midpointsOf(pair);
  const std::vector<std::pair<Point, Point>> walls = ringEdges(pair.ring);
  SegmentIndex index;
  index.build(walls);
  const auto seen = [&](Point p, Point q)
  {
    return !index.anyAlong(p, q,
                           [&](std::size_t i) { return segProperlyCross(p, q, walls[i].first, walls[i].second); });
  };
  std::vector<Point> line;
  for (std::size_t i = 0; i < middle.size();)
  {
    line.push_back(middle[i].at);
    std::size_t next = i + 1;
    for (std::size_t j = i + 2; j < middle.size() && dist(middle[i].at, middle[j].at) <= 0.5 * middle[i].width; ++j)
    {
      next = seen(middle[i].at, middle[j].at) ? j : next;
    }
    i = next;
  }
  return line;
}

// Closest place on points[from..to): distance and position along it.
struct Foot
{
  double distance = std::numeric_limits<double>::infinity();
  double along = 0.0;
};

Foot footOn(const std::vector<Point> &points, std::size_t from, std::size_t to, Point p)
{
  Foot best;
  double before = 0.0;
  for (std::size_t i = from; i + 1 < to; ++i)
  {
    const double length = dist(points[i], points[i + 1]);
    const double vx = static_cast<double>(points[i + 1].x - points[i].x);
    const double vy = static_cast<double>(points[i + 1].y - points[i].y);
    const double wx = static_cast<double>(p.x - points[i].x);
    const double wy = static_cast<double>(p.y - points[i].y);
    const double t = length > 0.0 ? std::clamp((wx * vx + wy * vy) / (length * length), 0.0, 1.0) : 0.0;
    const double d = std::hypot(wx - t * vx, wy - t * vy);
    if (d < best.distance)
    {
      best = {d, before + t * length};
    }
    before += length;
  }
  return best;
}

// The middle of a channel with, at every vertex, the way from the near end and the width of the channel.
struct BedLine
{
  std::vector<Point> at;
  std::vector<double> along;
  std::vector<double> width;
};

double widthAt(const IsobathPair &pair, Point p)
{
  return footOn(pair.ring, 0, pair.farEnd, p).distance + footOn(pair.ring, pair.farEnd, pair.ring.size(), p).distance;
}

// Appends the way from a to b in steps of at most a quarter of the width: a longer edge makes slivers with the mesh.
void stepTo(Point b, double width, std::vector<Point> &line)
{
  constexpr double kMostSteps = 64.0;
  const Point a = line.back();
  const double steps = width > 0.0 ? std::clamp(std::ceil(4.0 * dist(a, b) / width), 1.0, kMostSteps) : 1.0;
  const auto n = static_cast<std::int64_t>(steps);
  for (std::int64_t k = 1; k <= n; ++k)
  {
    const Point p{a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n};
    if (p != line.back())
    {
      line.push_back(p);
    }
  }
}

BedLine bedLineOf(const IsobathPair &pair)
{
  BedLine out;
  for (const Point p : middleLine(pair))
  {
    if (out.at.empty())
    {
      out.at.push_back(p);
      continue;
    }
    stepTo(p, std::min(widthAt(pair, out.at.back()), widthAt(pair, p)), out.at);
  }
  double along = 0.0;
  for (std::size_t i = 0; i < out.at.size(); ++i)
  {
    along += i > 0 ? dist(out.at[i - 1], out.at[i]) : 0.0;
    out.along.push_back(along);
    out.width.push_back(widthAt(pair, out.at[i]));
  }
  return out;
}

// One sounding of a channel: place along the bed, depth below the walls (not positive if it is shallower), and the
// height of the section where it was taken, 1 on the middle and 0 at a wall.
struct Reading
{
  Point at;
  double along = 0.0;
  double below = 0.0;
  double section = 1.0;
  double width = 0.0; // of the channel there
};

// Soundings on the sections of the line; one past an end of it, in a pool that the channel opens to, tells nothing.
std::vector<Reading> readingsOf(const SparseChart &chart, const IsobathPair &pair, const std::vector<Point> &line)
{
  const auto [left, right] =
      std::minmax_element(pair.ring.begin(), pair.ring.end(), [](Point a, Point b) { return a.x < b.x; });
  const RingRegion water(pair.ring);
  std::vector<Reading> out;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || s.pos.x < left->x || s.pos.x > right->x ||
        water.side(s.pos) != RingSide::Inside)
    {
      continue;
    }
    const double a = footOn(pair.ring, 0, pair.farEnd, s.pos).distance;
    const double b = footOn(pair.ring, pair.farEnd, pair.ring.size(), s.pos).distance;
    const double offset = std::isfinite(a + b) ? std::abs(a - b) / (a + b) : 0.0;
    const Foot foot = footOn(line, 0, line.size(), s.pos);
    if (foot.distance <= 0.5 * (a + b))
    {
      out.push_back({s.pos, foot.along, s.depth - pair.level, 1.0 - offset * offset, a + b});
    }
  }
  std::sort(out.begin(), out.end(), [](const Reading &p, const Reading &q)
            { return std::tie(p.along, p.below, p.section) < std::tie(q.along, q.below, q.section); });
  return out;
}

struct Profile
{
  std::vector<double> depth;  // on the middle, at every reading
  std::vector<double> missed; // at every reading, how far off the profile without that reading is
  double error = std::numeric_limits<double>::infinity();
};

// The tridiagonal system of a profile, eliminated from both ends.
struct ProfileSystem
{
  std::vector<double> tie; // from a reading to the next one
  std::vector<double> diag;
  std::vector<double> down;
  std::vector<double> up;
  std::vector<double> y;
};

ProfileSystem eliminate(const std::vector<Reading> &r, double smoothing)
{
  const std::size_t n = r.size();
  ProfileSystem out{std::vector<double>(n), std::vector<double>(n), {}, {}, std::vector<double>(n)};
  const double unit = smoothing * (r.back().along - r.front().along + 1.0) / static_cast<double>(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    out.tie[i] = i + 1 < n ? unit / std::max(1.0, r[i + 1].along - r[i].along) : 0.0;
    // The floor keeps readings at a wall from making the system singular; they still say nothing.
    out.diag[i] = std::max(1e-6, r[i].section * r[i].section) + out.tie[i] + (i > 0 ? out.tie[i - 1] : 0.0);
  }
  out.down = out.up = out.diag;
  out.y[0] = r[0].section * r[0].below;
  for (std::size_t i = 1; i < n; ++i)
  {
    out.down[i] -= out.tie[i - 1] * out.tie[i - 1] / out.down[i - 1];
    out.y[i] = r[i].section * r[i].below + out.tie[i - 1] / out.down[i - 1] * out.y[i - 1];
    out.up[n - 1 - i] -= out.tie[n - 1 - i] * out.tie[n - 1 - i] / out.up[n - i];
  }
  return out;
}

// Depth D of the middle at the readings: least sum of (below - D section)^2 + smoothing * integral of D'^2. The two
// eliminations also give the diagonal of the inverse, and that the leave-one-out error.
Profile fitProfile(const std::vector<Reading> &r, double smoothing)
{
  const std::size_t n = r.size();
  const ProfileSystem sys = eliminate(r, smoothing);
  Profile out{std::vector<double>(n), std::vector<double>(n), 0.0};
  for (std::size_t i = n; i-- > 0;)
  {
    out.depth[i] = (sys.y[i] + (i + 1 < n ? sys.tie[i] * out.depth[i + 1] : 0.0)) / sys.down[i];
    const double leverage = r[i].section * r[i].section / (sys.down[i] + sys.up[i] - sys.diag[i]);
    out.missed[i] = (r[i].below - out.depth[i] * r[i].section) / std::max(1e-9, 1.0 - leverage);
    out.error += out.missed[i] * out.missed[i] / static_cast<double>(n);
  }
  return out;
}

Profile bestProfile(const std::vector<Reading> &readings)
{
  Profile best;
  for (int half = -8; half <= 6; ++half) // half decades from 1e-4 to 1e3
  {
    Profile trial = fitProfile(readings, std::pow(10.0, 0.5 * half));
    if (trial.error < best.error)
    {
      best = std::move(trial);
    }
  }
  return best;
}

double profileAt(const std::vector<Reading> &r, const Profile &profile, double along)
{
  const auto next =
      std::lower_bound(r.begin(), r.end(), along, [](const Reading &p, double value) { return p.along < value; });
  if (next == r.begin())
  {
    return profile.depth.front();
  }
  if (next == r.end())
  {
    return profile.depth.back();
  }
  const auto i = static_cast<std::size_t>(next - r.begin());
  const double t = (along - r[i - 1].along) / (r[i].along - r[i - 1].along);
  return profile.depth[i - 1] + t * (profile.depth[i] - profile.depth[i - 1]);
}

// The soundings of the channel, each left out in turn, are told no worse by the profile than by the chart's own
// triangles. One sounding cannot be left out; then the profile stands, because the triangles alone dam the channel.
bool tellsMore(const std::vector<Reading> &readings, const Profile &profile, double level, ChartedFaces &faces)
{
  double ofProfile = 0.0;
  double ofChart = 0.0;
  for (std::size_t i = 0; readings.size() > 1 && i < readings.size(); ++i)
  {
    if (const std::optional<double> z = faces.without(readings[i].at))
    {
      const double off = level + readings[i].below - *z;
      ofProfile += profile.missed[i] * profile.missed[i];
      ofChart += off * off;
    }
  }
  return ofProfile <= ofChart;
}

// Deepest reading that speaks for a place: of those within half a width, and of the next one on either side along the
// channel, however far that one is. Between two readings the bed is interpolated, so the deeper one bounds it.
double deepestNear(const std::vector<Reading> &r, double along, double width)
{
  const auto next =
      std::lower_bound(r.begin(), r.end(), along, [](const Reading &p, double value) { return p.along < value; });
  double out = -std::numeric_limits<double>::infinity();
  for (auto it = next; it != r.end() && (it == next || it->along <= along + 0.5 * width); ++it)
  {
    out = std::max(out, it->below);
  }
  for (auto it = next; it != r.begin() && (it == next || std::prev(it)->along >= along - 0.5 * width); --it)
  {
    out = std::max(out, std::prev(it)->below);
  }
  return out;
}

// Between two readings the bed is told by both. Past the outermost ones a reading speaks for one width of the channel,
// as a sounding does for the sections of a pair (#255): the smaller of the widths where it was taken and at the place.
bool withinReach(const std::vector<Reading> &r, double along, double width)
{
  return along >= r.front().along - std::min(r.front().width, width) &&
         along <= r.back().along + std::min(r.back().width, width);
}

// What the soundings say about the line, per vertex.
struct BedDepths
{
  std::vector<char> deep;    // not told to be shallower than the walls
  std::vector<char> open;    // the chart does not have a slope there already
  std::vector<double> depth; // NaN where not told
  std::vector<double> most;  // deepest the soundings near the place allow; NaN where not told
};

// A stretch of the line, from one crossing of an isobath at the level of the walls or deeper to the next: vertices
// `from` to `to` without `to`.
struct Stretch
{
  std::size_t from = 0;
  std::size_t to = 0;
  double next = std::numeric_limits<double>::infinity(); // the shallower of the lines crossed at its ends
};

std::vector<Stretch> stretchesOf(const BedLine &line, double level, const ChartedFaces &faces)
{
  std::vector<Stretch> out(1);
  for (std::size_t i = 1; i < line.at.size(); ++i)
  {
    const double across = faces.lineAcross(line.at[i - 1], line.at[i], level);
    if (std::isfinite(across))
    {
      out.back().to = i;
      out.back().next = std::min(out.back().next, across);
      out.push_back({i, i, across});
    }
  }
  out.back().to = line.at.size();
  return out;
}

// The vertex of the line next to the place of a reading.
std::size_t vertexBeside(const BedLine &line, const Reading &r)
{
  const auto next = std::lower_bound(line.along.begin(), line.along.end(), r.along) - line.along.begin();
  const std::size_t i = std::min(static_cast<std::size_t>(next), line.at.size() - 1);
  return i > 0 && r.along - line.along[i - 1] < line.along[i] - r.along ? i - 1 : i;
}

// Places along the line of points of the chart, each looked for once.
class PlaceAlong
{
public:
  explicit PlaceAlong(const BedLine &line) : line_(line) {}

  // A triangle is not wholly past one of two places along the line.
  bool between(const std::array<Point, 3> &corners, double one, double other)
  {
    const auto [first, last] = std::minmax({of(corners[0]), of(corners[1]), of(corners[2])});
    return first <= std::max(one, other) && last >= std::min(one, other);
  }

private:
  double of(Point p)
  {
    const auto [it, fresh] = known_.try_emplace({p.x, p.y});
    if (fresh)
    {
      it->second = footOn(line_.at, 0, line_.at.size(), p).along;
    }
    return it->second;
  }

  const BedLine &line_;
  std::map<std::pair<std::int64_t, std::int64_t>, double> known_;
};

// The readings that speak for some place of a stretch, as in deepestNear().
std::vector<Reading> readingsFor(const Stretch &s, const BedLine &line, const std::vector<Reading> &all)
{
  double half = 0.0;
  for (std::size_t i = s.from; i < s.to; ++i)
  {
    half = std::max(half, 0.5 * line.width[i]);
  }
  const auto before = [](const Reading &r, double value) { return r.along < value; };
  auto first = std::lower_bound(all.begin(), all.end(), line.along[s.from], before);
  auto last = std::lower_bound(all.begin(), all.end(), line.along[s.to - 1], before);
  first = std::min(first == all.begin() ? first : std::prev(first),
                   std::lower_bound(all.begin(), all.end(), line.along[s.from] - half, before));
  last = last == all.end() ? last : std::next(last);
  while (last != all.end() && last->along <= line.along[s.to - 1] + half)
  {
    ++last;
  }
  return {first, last};
}

// How deep a sounding lets the bed on a stretch be. In the same water, all of its depth: no line lies between it and
// the line beside it, or there is a way round the end of the line on the part of the channel between them. Else the
// depth of the line that parts them.
double toldBy(const Reading &r, const Stretch &s, const BedLine &line, double level, ChartedFaces &faces)
{
  const double depth = level + r.below;
  const std::size_t near = vertexBeside(line, r);
  if (near >= s.from && near < s.to && std::isinf(faces.lineAcross(r.at, line.at[near], level)))
  {
    return depth;
  }
  PlaceAlong place(line);
  const double from = std::min(r.along, line.along[s.from]);
  const double to = std::max(r.along, line.along[s.to - 1]);
  const std::vector<Point> bed(line.at.begin() + static_cast<std::ptrdiff_t>(s.from),
                               line.at.begin() + static_cast<std::ptrdiff_t>(s.to));
  const auto within = [&](const std::array<Point, 3> &corners) { return place.between(corners, from, to); };
  return std::max(s.next, std::min(depth, faces.lineBetween(r.at, bed, s.next, depth, within)));
}

// Between two isobaths the bottom is no deeper than the next one (#262). Where the line has come out of a pool through
// the isobath round it, a sounding inside that pool tells nothing of a depth past the isobath; one outside does, and
// so does one with open water round the end of the isobath. Infinity where the line crosses no such isobath or is
// inside one.
std::vector<double> nextIsobath(const BedLine &line, const std::vector<Reading> &all, double level, ChartedFaces &faces)
{
  std::vector<double> out(line.at.size(), std::numeric_limits<double>::infinity());
  for (const Stretch &s : stretchesOf(line, level, faces))
  {
    const auto from = line.at.begin() + static_cast<std::ptrdiff_t>(s.from);
    const auto to = line.at.begin() + static_cast<std::ptrdiff_t>(s.to);
    if (std::isfinite(s.next) && std::any_of(from, to, [&](Point p) { return faces.besideShallower(p, s.next); }))
    {
      double most = s.next;
      for (const Reading &r : readingsFor(s, line, all))
      {
        most = level + r.below > most ? std::max(most, toldBy(r, s, line, level, faces)) : most;
      }
      std::fill(out.begin() + static_cast<std::ptrdiff_t>(s.from), out.begin() + static_cast<std::ptrdiff_t>(s.to),
                most);
    }
  }
  return out;
}

BedDepths depthsOn(const BedLine &line, const std::vector<Reading> &all, double level, ChartedFaces &faces)
{
  BedDepths out{std::vector<char>(line.at.size(), 1), std::vector<char>(line.at.size(), 1),
                std::vector<double>(line.at.size(), kUnknown), std::vector<double>(line.at.size(), kUnknown)};
  std::vector<Reading> below;
  std::copy_if(all.begin(), all.end(), std::back_inserter(below), [](const Reading &r) { return r.below > 0.0; });
  const Profile profile = below.empty() ? Profile{} : bestProfile(below);
  const bool told = !below.empty() && tellsMore(below, profile, level, faces);
  const std::vector<double> next = nextIsobath(line, all, level, faces);
  for (std::size_t i = 0; i < line.at.size() && !all.empty(); ++i)
  {
    const double most = deepestNear(all, line.along[i], line.width[i]);
    out.deep[i] = most > 0.0 ? 1 : 0;
    const double limit = faces.limitAt(line.at[i], level);
    const bool reached = told && most > 0.0 && withinReach(below, line.along[i], line.width[i]);
    const bool closed = std::isinf(limit) ? limit < 0.0 : !reached && !std::isnan(limit);
    // Beside a deeper line the chart has the slope already: without a depth the bed could only bend it.
    out.open[i] = closed ? 0 : 1;
    if (reached && !closed)
    {
      const double z = level + profileAt(below, profile, line.along[i]);
      out.most[i] = std::isnan(limit) ? kUnknown : std::min({level + most, limit, next[i]});
      out.depth[i] = std::isnan(limit) ? kUnknown : std::min(z, out.most[i]);
    }
  }
  return out;
}

// The runs of needed edges; edge i goes from vertex i to the next one.
std::vector<ChannelBed> piecesOf(const std::vector<Point> &at, const BedDepths &told, const std::vector<char> &needed)
{
  std::vector<ChannelBed> out;
  for (std::size_t i = 0; i < needed.size(); ++i)
  {
    if (needed[i] == 0)
    {
      continue;
    }
    if (i == 0 || needed[i - 1] == 0)
    {
      out.push_back({{at[i]}, {told.depth[i]}, {told.most[i]}, {}});
    }
    out.back().line.push_back(at[i + 1]);
    out.back().depth.push_back(told.depth[i + 1]);
    out.back().most.push_back(told.most[i + 1]);
  }
  return out;
}

// The pieces of the line in the water of the channel that keep edges from joining charted lines.
std::vector<ChannelBed> bedsIn(const SparseChart &chart, const IsobathPair &pair, ChartedFaces &faces)
{
  const BedLine line = bedLineOf(pair);
  if (line.at.size() < 2)
  {
    return {};
  }
  const BedDepths told = depthsOn(line, readingsOf(chart, pair, line.at), pair.level, faces);
  const std::set<int> water = faces.waterOf(pair.ring, pair.level);
  const auto wet = [&](std::size_t i) { return told.deep[i] != 0 && faces.inParts(line.at[i], water, pair.level); };
  const auto dams = [&](std::size_t i)
  {
    const ChartedFaces::Shot shot = faces.shotAcross(line.at[i], line.at[i + 1], pair.level);
    return shot == ChartedFaces::Shot::Walls ||
           (shot == ChartedFaces::Shot::Inside && told.open[i] != 0 && told.open[i + 1] != 0);
  };
  std::vector<char> needed;
  for (std::size_t i = 0; i + 1 < line.at.size(); ++i)
  {
    needed.push_back(dams(i) && wet(i) && wet(i + 1) ? 1 : 0);
  }
  return piecesOf(line.at, told, needed);
}

// What the chart says along the bed, and its shots are cut.
void lay(ChannelBed &bed, ChartedFaces &faces)
{
  for (std::size_t i = 0; i < bed.line.size(); ++i)
  {
    bed.charted.push_back(faces.depthAt(bed.line[i]));
    if (i > 0)
    {
      faces.cut(bed.line[i - 1], bed.line[i]);
    }
  }
}

} // namespace

std::vector<ChannelBed> findChannelBeds(const SparseChart &chart, const TinField &base,
                                        const std::vector<IsobathPair> &pairs)
{
  std::vector<const IsobathPair *> channels;
  for (const IsobathPair &pair : pairs)
  {
    if (pair.channel >= 0 && pair.ring.size() >= 4)
    {
      channels.push_back(&pair);
    }
  }
  std::vector<ChannelBed> out;
  if (channels.empty())
  {
    return out;
  }
  // A channel inside another one knows better where the deep water runs, so the deepest level goes first.
  std::stable_sort(channels.begin(), channels.end(),
                   [](const IsobathPair *a, const IsobathPair *b) { return a->level > b->level; });
  ChartedFaces faces(base, chart);
  for (const IsobathPair *pair : channels)
  {
    std::vector<ChannelBed> found = bedsIn(chart, *pair, faces);
    std::for_each(found.begin(), found.end(), [&](ChannelBed &bed) { lay(bed, faces); });
    std::move(found.begin(), found.end(), std::back_inserter(out));
  }
  return out;
}

} // namespace leadline
