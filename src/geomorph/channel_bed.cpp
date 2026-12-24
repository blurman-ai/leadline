#include "geomorph/channel_bed.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include "chart_reader.h"
#include "geomorph/channel_middle.h"
#include "geomorph/charted_faces.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"

namespace leadline
{

namespace
{

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();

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

// Deepest reading that speaks for a place: of those within half a width, and of the nearest one on either side.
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
};

BedDepths depthsOn(const ChannelMiddle &line, const std::vector<Reading> &all, double level, ChartedFaces &faces)
{
  BedDepths out{std::vector<char>(line.at.size(), 1), std::vector<char>(line.at.size(), 1),
                std::vector<double>(line.at.size(), kUnknown)};
  std::vector<Reading> below;
  std::copy_if(all.begin(), all.end(), std::back_inserter(below), [](const Reading &r) { return r.below > 0.0; });
  const Profile profile = below.empty() ? Profile{} : bestProfile(below);
  const bool told = !below.empty() && tellsMore(below, profile, level, faces);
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
      const double z = level + std::min(most, profileAt(below, profile, line.along[i]));
      out.depth[i] = std::isnan(limit) ? kUnknown : std::min(z, limit);
    }
  }
  return out;
}

// The runs of needed edges; edge i goes from vertex i to the next one.
std::vector<ChannelBed> piecesOf(const std::vector<Point> &at, const std::vector<double> &depth,
                                 const std::vector<char> &needed)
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
      out.push_back({{at[i]}, {depth[i]}, {}});
    }
    out.back().line.push_back(at[i + 1]);
    out.back().depth.push_back(depth[i + 1]);
  }
  return out;
}

// The pieces of the line in the water of the channel that keep edges from joining charted lines.
std::vector<ChannelBed> bedsIn(const SparseChart &chart, const IsobathPair &pair, ChartedFaces &faces)
{
  const ChannelMiddle line = channelMiddle(pair);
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
  return piecesOf(line.at, told.depth, needed);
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
  ChartedFaces faces(base);
  for (const IsobathPair *pair : channels)
  {
    std::vector<ChannelBed> found = bedsIn(chart, *pair, faces);
    std::for_each(found.begin(), found.end(), [&](ChannelBed &bed) { lay(bed, faces); });
    std::move(found.begin(), found.end(), std::back_inserter(out));
  }
  return out;
}

} // namespace leadline
