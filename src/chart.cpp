#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

#include "chart_ops.h"
#include "chart_reader.h"
#include "chart_writer.h"
#include "contour_extract.h"
#include "contour_generalize.h"
#include "quantizer.h"
#include "seabed.h"
#include "truth_field.h"

namespace leadline
{

namespace
{

struct SoundingCandidate
{
  int i = 0;
  int j = 0;
  double score = 0.0;
  int priority = 0;
};

struct CandidateShape
{
  int pitPairs = 0;
  bool strictBank = true;
  double pitScore = 0.0;
  double bankScore = 0.0;
};

struct SoundingLimits
{
  int channelSupplemental = 0;
  int outsideSupplemental = 0;
};

double contourInterval(const std::vector<double> &levels)
{
  if (levels.size() < 2)
  {
    return 5.0;
  }
  std::vector<double> sorted = levels;
  std::sort(sorted.begin(), sorted.end());
  double best = std::numeric_limits<double>::max();
  for (std::size_t k = 1; k < sorted.size(); ++k)
  {
    best = std::min(best, sorted[k] - sorted[k - 1]);
  }
  return best > 0.0 && best < std::numeric_limits<double>::max() ? best : 5.0;
}

std::int64_t dist2PointSegmentGrid(const Point &p, const Segment &s)
{
  const auto vx = static_cast<double>(s.b.x - s.a.x);
  const auto vy = static_cast<double>(s.b.y - s.a.y);
  const auto wx = static_cast<double>(p.x - s.a.x);
  const auto wy = static_cast<double>(p.y - s.a.y);
  const double len2 = vx * vx + vy * vy;
  const double t = len2 > 0.0 ? std::clamp((wx * vx + wy * vy) / len2, 0.0, 1.0) : 0.0;
  const double dx = static_cast<double>(s.a.x) + t * vx - static_cast<double>(p.x);
  const double dy = static_cast<double>(s.a.y) + t * vy - static_cast<double>(p.y);
  return static_cast<std::int64_t>(std::llround(dx * dx + dy * dy));
}

bool nearBreakLine(const Point &p, const std::vector<Segment> &breakLines, std::int64_t radiusGrid)
{
  const std::int64_t r2 = radiusGrid * radiusGrid;
  for (const Segment &line : breakLines)
  {
    if (dist2PointSegmentGrid(p, line) <= r2)
    {
      return true;
    }
  }
  return false;
}

CandidateShape candidateShape(const TruthField &field, int i, int j, int step)
{
  constexpr std::array<std::array<int, 4>, 4> kPairs = {{
      {{1, 0, -1, 0}},
      {{0, 1, 0, -1}},
      {{1, 1, -1, -1}},
      {{1, -1, -1, 1}},
  }};
  const double z = field.at(i, j);
  CandidateShape out;
  for (const auto &p : kPairs)
  {
    const double a = field.at(i + p[0] * step, j + p[1] * step);
    const double b = field.at(i + p[2] * step, j + p[3] * step);
    if (z > a && z > b)
    {
      ++out.pitPairs;
      out.pitScore = std::max(out.pitScore, std::min(z - a, z - b));
    }
    out.strictBank = out.strictBank && z < a && z < b;
    out.bankScore = std::max(out.bankScore, std::min(a - z, b - z));
  }
  return out;
}

void addIfProminent(int i, int j, const CandidateShape &s, double minProminence, std::vector<SoundingCandidate> &out)
{
  if (s.pitPairs == 4 && s.pitScore >= minProminence)
  {
    out.push_back(SoundingCandidate{i, j, s.pitScore, 0});
  }
  else if (s.pitPairs >= 3 && s.pitScore >= minProminence)
  {
    out.push_back(SoundingCandidate{i, j, s.pitScore, 1});
  }
  else if (s.pitPairs >= 2 && s.pitScore >= minProminence)
  {
    out.push_back(SoundingCandidate{i, j, s.pitScore, 2});
  }
  if (s.strictBank && s.bankScore >= minProminence)
  {
    out.push_back(SoundingCandidate{i, j, s.bankScore, 0});
  }
}

std::vector<SoundingCandidate> collectCandidates(const TruthField &field, const Quantizer &quant,
                                                 const ChartBuildOptions &opts, int step, double minProminence)
{
  std::vector<SoundingCandidate> candidates;
  for (int j = step; j + step < field.ny(); j += step)
  {
    for (int i = step; i + step < field.nx(); i += step)
    {
      const Point p = quant.toGrid(field.worldX(i), field.worldY(j));
      const auto protect =
          static_cast<std::int64_t>(std::llround(step * std::max(field.dx(), field.dy()) * quant.scaleX()));
      if (!nearBreakLine(p, opts.breakLines, protect))
      {
        addIfProminent(i, j, candidateShape(field, i, j, step), minProminence, candidates);
      }
    }
  }
  return candidates;
}

void sortCandidates(std::vector<SoundingCandidate> &candidates)
{
  std::sort(candidates.begin(), candidates.end(),
            [](const SoundingCandidate &a, const SoundingCandidate &b)
            {
              if (a.score != b.score)
              {
                return a.score > b.score;
              }
              if (a.j != b.j)
              {
                return a.j < b.j;
              }
              return a.i < b.i;
            });
}

bool keepCandidate(const SoundingCandidate &c, const TruthField &field, SoundingLimits &lim)
{
  const double x = field.worldX(c.i);
  const double y = field.worldY(c.j);
  const double channelX = 520.0 + 120.0 * std::sin(0.0055 * y);
  const bool inChannel = std::fabs(x - channelX) < 80.0;
  if (c.priority == 1 && inChannel)
  {
    return lim.channelSupplemental++ < 5;
  }
  if (c.priority > 0 && !inChannel)
  {
    return lim.outsideSupplemental++ < 11;
  }
  return !(c.priority == 2 && inChannel);
}

std::vector<Sounding> materializeSoundings(const TruthField &field, const Quantizer &quant,
                                           const std::vector<SoundingCandidate> &candidates)
{
  SoundingLimits lim;

  std::vector<Sounding> soundings;
  soundings.reserve(candidates.size());
  for (const SoundingCandidate &c : candidates)
  {
    if (keepCandidate(c, field, lim))
    {
      soundings.push_back(Sounding{quant.toGrid(field.worldX(c.i), field.worldY(c.j)), field.at(c.i, c.j)});
    }
  }
  return soundings;
}

std::vector<Sounding> cartographicSoundings(const TruthField &field, const Quantizer &quant,
                                            const ChartBuildOptions &opts)
{
  const int step = std::max(1, opts.soundingStep);
  const double minProminence = std::max(0.25, contourInterval(opts.levels) * 0.05);
  std::vector<SoundingCandidate> candidates = collectCandidates(field, quant, opts, step, minProminence);
  sortCandidates(candidates);
  return materializeSoundings(field, quant, candidates);
}

void addUniqueSounding(std::vector<Sounding> &soundings, const TruthField &field, const Quantizer &quant, int i, int j)
{
  const Point p = quant.toGrid(field.worldX(i), field.worldY(j));
  for (const Sounding &s : soundings)
  {
    if (s.pos == p)
    {
      return;
    }
  }
  // Neatline point — technical support, not cartographic observation (095).
  soundings.push_back(Sounding{p, field.at(i, j), SoundingRole::NeatlineSupport});
}

void addNeatlineSoundings(const TruthField &field, const Quantizer &quant, int step, std::vector<Sounding> &soundings)
{
  const int stride = std::max(1, step * 2);
  for (int i = 0; i < field.nx(); i += stride)
  {
    addUniqueSounding(soundings, field, quant, i, 0);
    addUniqueSounding(soundings, field, quant, i, field.ny() - 1);
  }
  for (int j = 0; j < field.ny(); j += stride)
  {
    addUniqueSounding(soundings, field, quant, 0, j);
    addUniqueSounding(soundings, field, quant, field.nx() - 1, j);
  }
  addUniqueSounding(soundings, field, quant, field.nx() - 1, field.ny() - 1);
}

} // namespace

DeparePolygon buildDepare(const TruthField &field, double zmin, double zmax, const Quantizer &quant)
{
  DeparePolygon dep;
  dep.zmin = zmin;
  dep.zmax = zmax;
  const std::vector<Segment> lo = extractLevel(field, zmin, quant);
  const std::vector<Segment> hi = extractLevel(field, zmax, quant);
  dep.boundary.insert(dep.boundary.end(), lo.begin(), lo.end());
  dep.boundary.insert(dep.boundary.end(), hi.begin(), hi.end());
  return dep;
}

Wall buildWall(const SeabedParams &params, const Quantizer &quant)
{
  // Dense polyline along quay: wall nodes must be DENSER than soundings, else faces at wall are
  // long slivers and side-dependent z-doubles (054) average into naive. Real wall in chart
  // also dense (vertices along quay). Step ~20 m.
  Wall wall;
  wall.type = WallType::Quay;
  wall.drySideHeightM = 0.0; // synthetic truth puts the dry/quay side at datum
  const double step = 20.0;
  const int n = std::max(1, static_cast<int>(std::round((params.wallY1 - params.wallY0) / step)));
  for (int i = 0; i <= n; ++i)
  {
    const double y = params.wallY0 + (params.wallY1 - params.wallY0) * static_cast<double>(i) / n;
    wall.line.push_back(quant.toGrid(params.wallX, y));
  }
  return wall;
}

std::vector<double> ladderLevels(double step, double maxLevel)
{
  std::vector<double> levels;
  for (double lv = step; lv <= maxLevel + 1e-9; lv += step)
  {
    levels.push_back(lv);
  }
  return levels;
}

SparseChart buildSparseChart(const TruthField &field, const Quantizer &quant, const ChartBuildOptions &opts)
{
  SparseChart chart;
  // 135/133: buildSparseChart is the FABRICATION side — quant is always isotropic here (synthetic
  // chart), so scaleX == scaleY and every quant.scaleX() below is exact.
  chart.scaleX = quant.scaleX();
  chart.scaleY = quant.scaleY();
  chart.originX = quant.originX();
  chart.originY = quant.originY();
  chart.contours.reserve(opts.levels.size());
  for (double level : opts.levels)
  {
    const std::vector<Segment> &breakLines = level >= opts.depareZmin ? opts.breakLines : std::vector<Segment>{};
    chart.contours.push_back(Contour{level, extractLevel(field, level, quant, breakLines)});
  }
  if (opts.targetScaleDenom > 0.0)
  {
    // epsilon[grid] = 0.3 mm × scale denominator × (units/m). 0.3 mm is IHO S-4 lower bound.
    constexpr double kGeneralizeMm = 0.3;
    // At break-lines, keep full contour density in radius ~25 m (≈ wall node step), else
    // long edge along constraint spawns sliver (JOURNEY §59).
    constexpr double kBreakLineProtectMeters = 25.0;
    const double epsMeters = kGeneralizeMm * 1e-3 * opts.targetScaleDenom;
    const auto epsGrid = static_cast<std::int64_t>(std::llround(epsMeters * quant.scaleX()));
    const auto protectGrid = static_cast<std::int64_t>(std::llround(kBreakLineProtectMeters * quant.scaleX()));
    for (Contour &c : chart.contours)
    {
      c = generalizeContour(c, epsGrid, opts.protectLines, protectGrid, opts.smoothContourCorners);
    }
  }
  chart.soundings = cartographicSoundings(field, quant, opts);
  addNeatlineSoundings(field, quant, opts.soundingStep, chart.soundings);
  chart.depare.push_back(buildDepare(field, opts.depareZmin, opts.depareZmax, quant));
  return chart;
}

namespace
{

void writeSegments(std::ofstream &out, const std::vector<Segment> &segs)
{
  for (const Segment &s : segs)
  {
    out << s.a.x << ' ' << s.a.y << ' ' << s.b.x << ' ' << s.b.y << '\n';
  }
}

std::vector<Segment> readSegments(std::ifstream &in, std::size_t n)
{
  std::vector<Segment> segs(n);
  for (std::size_t k = 0; k < n; ++k)
  {
    in >> segs[k].a.x >> segs[k].a.y >> segs[k].b.x >> segs[k].b.y;
  }
  return segs;
}

void readContourBlock(std::ifstream &in, SparseChart &chart)
{
  double level = 0.0;
  std::size_t n = 0;
  in >> level >> n;
  chart.contours.push_back(Contour{level, readSegments(in, n)});
}

void readSoundingBlock(std::ifstream &in, SparseChart &chart)
{
  std::size_t n = 0;
  in >> n;
  for (std::size_t k = 0; k < n; ++k)
  {
    Sounding s;
    in >> s.pos.x >> s.pos.y >> s.depth;
    chart.soundings.push_back(s);
  }
}

void readDepareBlock(std::ifstream &in, SparseChart &chart, bool dredged)
{
  double zmin = 0.0;
  double zmax = 0.0;
  std::size_t n = 0;
  in >> zmin >> zmax >> n;
  DeparePolygon d;
  d.dredged = dredged;
  d.zmin = zmin;
  d.zmax = zmax;
  d.boundary = readSegments(in, n);
  chart.depare.push_back(d);
}

void readLandBlock(std::ifstream &in, SparseChart &chart)
{
  std::size_t n = 0;
  in >> n;
  LandArea l;
  l.boundary = readSegments(in, n);
  chart.land.push_back(l);
}

void readWallBlock(std::ifstream &in, SparseChart &chart)
{
  Wall w;
  std::string first;
  in >> first;
  std::size_t n = 0;
  if (first == "COASTLINE" || first == "QUAY")
  {
    w.type = first == "QUAY" ? WallType::Quay : WallType::Coastline;
    in >> w.drySideHeightM >> n;
  }
  else
  {
    n = static_cast<std::size_t>(std::stoull(first)); // legacy untyped WALL: dominant ENC COALNE semantics
  }
  for (std::size_t k = 0; k < n; ++k)
  {
    Point p;
    in >> p.x >> p.y;
    w.line.push_back(p);
  }
  chart.walls.push_back(w);
}

// META line: backward-compatible. Legacy 3-token "scale originX originY" (isotropic) OR new 4-token
// "scaleX scaleY originX originY" (133, anisotropic one-to-one ingest).
void parseMeta(std::ifstream &in, SparseChart &chart)
{
  std::string rest;
  std::getline(in, rest);
  std::istringstream ss(rest);
  std::vector<double> vals;
  double v = 0.0;
  while (ss >> v)
  {
    vals.push_back(v);
  }
  const bool twoScale = vals.size() >= 4;
  chart.scaleX = vals[0];
  chart.scaleY = twoScale ? vals[1] : vals[0];
  chart.originX = vals[twoScale ? 2 : 1];
  chart.originY = vals[twoScale ? 3 : 2];
}

void readBlock(const std::string &kw, std::ifstream &in, SparseChart &chart)
{
  if (kw == "META")
  {
    parseMeta(in, chart);
  }
  else if (kw == "CONTOUR")
  {
    readContourBlock(in, chart);
  }
  else if (kw == "SOUNDING")
  {
    readSoundingBlock(in, chart);
  }
  else if (kw == "DEPARE" || kw == "DRGARE")
  {
    readDepareBlock(in, chart, kw == "DRGARE");
  }
  else if (kw == "WALL")
  {
    readWallBlock(in, chart);
  }
  else if (kw == "LAND")
  {
    readLandBlock(in, chart);
  }
}

void writeWalls(std::ofstream &out, const std::vector<Wall> &walls)
{
  for (const Wall &w : walls)
  {
    out << "WALL " << (w.type == WallType::Quay ? "QUAY" : "COASTLINE") << ' ' << w.drySideHeightM << ' '
        << w.line.size() << '\n';
    for (const Point &p : w.line)
    {
      out << p.x << ' ' << p.y << '\n';
    }
  }
}

} // namespace

bool boundaryContainsPoint(const std::vector<Segment> &boundary, double x, double y)
{
  bool inside = false;
  for (const Segment &s : boundary)
  {
    const double ay = static_cast<double>(s.a.y);
    const double by = static_cast<double>(s.b.y);
    if ((ay > y) == (by > y))
    {
      continue;
    }
    const double ax = static_cast<double>(s.a.x);
    const double bx = static_cast<double>(s.b.x);
    if (ax + (y - ay) / (by - ay) * (bx - ax) > x)
    {
      inside = !inside;
    }
  }
  return inside;
}

void writeChartHeader(std::ostream &out, const SparseChart &chart)
{
  out << "# leadline sparse chart v1";
  const std::string georef = chartGeorefPayload(chart.georef);
  if (!georef.empty())
    out << ' ' << georef;
  out << '\n';
}

void writeChart(const SparseChart &chart, const std::string &path)
{
  std::ofstream out(path);
  out << std::setprecision(17);
  writeChartHeader(out, chart);
  out << "META " << chart.scaleX << ' ' << chart.scaleY << ' ' << chart.originX << ' ' << chart.originY << '\n';
  for (const Contour &c : chart.contours)
  {
    out << "CONTOUR " << c.level << ' ' << c.segments.size() << '\n';
    writeSegments(out, c.segments);
  }
  out << "SOUNDING " << chart.soundings.size() << '\n';
  for (const Sounding &s : chart.soundings)
  {
    out << s.pos.x << ' ' << s.pos.y << ' ' << s.depth << '\n';
  }
  for (const DeparePolygon &d : chart.depare)
  {
    out << (d.dredged ? "DRGARE " : "DEPARE ") << d.zmin << ' ' << d.zmax << ' ' << d.boundary.size() << '\n';
    writeSegments(out, d.boundary);
  }
  writeWalls(out, chart.walls);
  for (const LandArea &l : chart.land)
  {
    out << "LAND " << l.boundary.size() << '\n';
    writeSegments(out, l.boundary);
  }
}

SparseChart readChart(const std::string &path)
{
  std::ifstream in(path);
  std::string header;
  std::getline(in, header);
  SparseChart chart;
  parseChartGeoref(header, chart.georef);
  std::string kw;
  while (in >> kw)
  {
    readBlock(kw, in, chart);
  }
  return chart;
}

std::vector<DeparePolygon> filterRedundantDepare(const SparseChart &chart)
{
  if (chart.contours.empty() || chart.depare.empty())
  {
    return chart.depare;
  }
  constexpr double kEps = 1e-6;
  const bool hasShore = !chart.land.empty() || !chart.walls.empty();
  auto hasLevel = [&](double z)
  {
    if (hasShore && std::abs(z) <= kEps)
      return true;
    for (const Contour &c : chart.contours)
      if (std::abs(c.level - z) <= kEps &&
          std::any_of(c.segments.begin(), c.segments.end(), [](const Segment &s) { return !s.restored; }))
        return true;
    return false;
  };
  std::vector<DeparePolygon> out;
  out.reserve(chart.depare.size());
  for (const DeparePolygon &d : chart.depare)
  {
    const bool duplicatesContours = (d.zmax > d.zmin + kEps) && hasLevel(d.zmin) && hasLevel(d.zmax);
    if (!duplicatesContours)
    {
      out.push_back(d);
    }
  }
  return out;
}

} // namespace leadline
