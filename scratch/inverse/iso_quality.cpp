// iso_quality.cpp — shape-quality metrics for stitched isobath polylines.
//
// Input: .plot files whose lines are
//   PLAN REF   x1 y1 x2 y2
//   PLAN RECON x1 y1 x2 y2
// Segments are stitched into polylines (endpoint tolerance 1e-3 m), then
// resampled uniformly at ds = 10 m for scale-invariant shape metrics
// (ds = 3 m for the short-arm maxTurn3).
//
// Metrics
//   1. McMaster/Arkin angularity: signed turning angle between 10 m chords
//      and between 25 m arms; maxTurn10, p99Turn10, spikes50, maxTurn25.
//      maxTurn3 is the same chord-turn metric on a 3 m resample: it sees narrow
//      (~8 m) Z-steps whose two opposite turns the 10 m arm steps over.
//   2. Plazanet inflection density: sign flips of signed turning angle
//      (|theta| < 5 deg ignored), reported per km.
//   3. Bending energy: (1/L) * sum(theta_rad^2 / ds) * 1e4.
//   4. Raw long-chord faceting: maxSegM, p95SegM, maxStickTurn (turn at a
//      vertex adjacent to a raw segment > 100 m).
//
// Worst turn10 locations (--worst N, default 0 = off): after the summary table,
// the N largest |turn10| above 40 deg among the synthetic (RECON) polylines are
// printed with their location and the raw segment lengths meeting at the nearby
// raw vertex (segPrev_m, segNext_m). Turn10 is sampled every 10 m, and the
// resampled points are collinear inside a raw segment, so a nonzero turn always
// sits within one ds of a raw vertex; that vertex's two segments are the ones
// that produced the kink.
//
// Build: g++ -O2 -std=c++17 -Wall -Wextra -o data-local/inverse/iso_quality
//        scratch/inverse/iso_quality.cpp
// Run:   ./data-local/inverse/iso_quality --selftest
//        ./data-local/inverse/iso_quality [--out report.txt] [--worst N] file.plot ...

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg2Rad = kPi / 180.0;
constexpr double kTol = 1e-3;   // endpoint stitching tolerance (m)
constexpr double kDs = 10.0;    // resampling step (m)
constexpr double kDsShort = 3.0; // short resampling step for maxTurn3 (m)
constexpr double kArm = 25.0;   // long-arm turning angle (m)
constexpr double kStick = 100.0; // raw segment length that makes a "stick" (m)
constexpr double kWorstTurnDeg = 40.0; // --worst threshold on |turn10| (deg)

struct Point
{
  double x;
  double y;
};

struct Segment
{
  double x1;
  double y1;
  double x2;
  double y2;
};

struct Chain
{
  std::vector<Point> pts;
  std::vector<double> cum; // cumulative arc length, cum[0] == 0
  double length = 0.0;
};

struct Metrics
{
  double maxTurn10 = 0.0;
  double p99Turn10 = 0.0;
  int spikes50 = 0;
  double maxTurn25 = 0.0;
  double maxTurn3 = 0.0;
  double wiggleKm = 0.0;
  double bendEnergy = 0.0;
  double maxSegM = 0.0;
  double p95SegM = 0.0;
  double maxStickTurn = 0.0;
  double totalLengthM = 0.0;
};

struct Gate
{
  double wiggleRatio = 1.0;
  double energyRatio = 1.0;
  bool fail = false;
};

struct TurnHit
{
  std::string file;
  int chain = 0;
  Point at{0.0, 0.0};
  double turnDeg = 0.0;   // signed turn10 at the sample
  double segPrevM = 0.0;  // raw segment before the nearest raw vertex
  double segNextM = 0.0;  // raw segment after it
};

double dist(const Point &a, const Point &b)
{
  return std::hypot(b.x - a.x, b.y - a.y);
}

double signedTurn(const Point &a, const Point &b, const Point &c)
{
  const double v1x = b.x - a.x;
  const double v1y = b.y - a.y;
  const double v2x = c.x - b.x;
  const double v2y = c.y - b.y;
  return std::atan2(v1x * v2y - v1y * v2x, v1x * v2x + v1y * v2y) / kDeg2Rad;
}

bool samePoint(const Point &a, const Point &b)
{
  return std::fabs(a.x - b.x) <= kTol && std::fabs(a.y - b.y) <= kTol;
}

double percentile(std::vector<double> v, double p)
{
  if (v.empty())
    return 0.0;
  std::sort(v.begin(), v.end());
  if (v.size() == 1)
    return v.front();
  const double idx = p * static_cast<double>(v.size() - 1);
  const std::size_t lo = static_cast<std::size_t>(std::floor(idx));
  const std::size_t hi = static_cast<std::size_t>(std::ceil(idx));
  const double frac = idx - static_cast<double>(lo);
  return v[lo] * (1.0 - frac) + v[hi] * frac;
}

Point pointAt(const Chain &c, double s)
{
  if (s <= 0.0)
    return c.pts.front();
  if (s >= c.length)
    return c.pts.back();
  const std::size_t hi =
      static_cast<std::size_t>(std::upper_bound(c.cum.begin(), c.cum.end(), s) - c.cum.begin());
  const std::size_t lo = hi - 1;
  const double span = c.cum[hi] - c.cum[lo];
  const double t = span > 0.0 ? (s - c.cum[lo]) / span : 0.0;
  return {c.pts[lo].x + t * (c.pts[hi].x - c.pts[lo].x),
          c.pts[lo].y + t * (c.pts[hi].y - c.pts[lo].y)};
}

std::vector<Chain> stitch(const std::vector<Segment> &segs)
{
  std::vector<char> used(segs.size(), 0);
  std::vector<Chain> chains;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    if (used[i])
      continue;
    used[i] = 1;
    std::deque<Point> dq;
    dq.push_back({segs[i].x1, segs[i].y1});
    dq.push_back({segs[i].x2, segs[i].y2});
    bool grew = true;
    while (grew)
    {
      grew = false;
      for (std::size_t j = 0; j < segs.size(); ++j)
      {
        if (used[j])
          continue;
        const Point s{segs[j].x1, segs[j].y1};
        const Point e{segs[j].x2, segs[j].y2};
        if (samePoint(e, dq.front()))
        {
          dq.push_front(s);
        }
        else if (samePoint(s, dq.front()))
        {
          dq.push_front(e);
        }
        else if (samePoint(s, dq.back()))
        {
          dq.push_back(e);
        }
        else if (samePoint(e, dq.back()))
        {
          dq.push_back(s);
        }
        else
        {
          continue;
        }
        used[j] = 1;
        grew = true;
      }
    }
    Chain c;
    for (const Point &p : dq)
    {
      if (c.pts.empty() || dist(c.pts.back(), p) > 1e-9)
        c.pts.push_back(p);
    }
    c.cum.push_back(0.0);
    for (std::size_t k = 1; k < c.pts.size(); ++k)
      c.cum.push_back(c.cum.back() + dist(c.pts[k - 1], c.pts[k]));
    c.length = c.cum.back();
    chains.push_back(std::move(c));
  }
  return chains;
}

std::vector<Point> resample(const Chain &c, double ds)
{
  std::vector<Point> out;
  const int n = static_cast<int>(std::floor(c.length / ds + 1e-9));
  for (int k = 0; k <= n; ++k)
    out.push_back(pointAt(c, k * ds));
  return out;
}

Metrics analyze(const std::vector<Segment> &segs)
{
  Metrics m;
  std::vector<double> segLens;
  segLens.reserve(segs.size());
  for (const Segment &s : segs)
    segLens.push_back(std::hypot(s.x2 - s.x1, s.y2 - s.y1));
  m.maxSegM = segLens.empty() ? 0.0 : *std::max_element(segLens.begin(), segLens.end());
  m.p95SegM = percentile(segLens, 0.95);

  const std::vector<Chain> chains = stitch(segs);
  std::vector<double> turns10;
  std::vector<double> turns25;
  double bendSum = 0.0;
  long flips = 0;

  for (const Chain &c : chains)
  {
    m.totalLengthM += c.length;
    if (c.pts.size() < 2)
      continue;

    const std::vector<Point> rp = resample(c, kDs);
    std::vector<double> th;
    th.reserve(rp.size() > 2 ? rp.size() - 2 : 0);
    for (std::size_t k = 1; k + 1 < rp.size(); ++k)
      th.push_back(signedTurn(rp[k - 1], rp[k], rp[k + 1]));
    for (const double t : th)
    {
      turns10.push_back(t);
      const double rad = t * kDeg2Rad;
      bendSum += rad * rad / kDs;
    }

    const std::vector<Point> rp3 = resample(c, kDsShort);
    for (std::size_t k = 1; k + 1 < rp3.size(); ++k)
      m.maxTurn3 = std::max(m.maxTurn3,
                            std::fabs(signedTurn(rp3[k - 1], rp3[k], rp3[k + 1])));

    int prevSign = 0;
    for (const double t : th)
    {
      if (std::fabs(t) < 5.0)
        continue;
      const int sign = t > 0.0 ? 1 : -1;
      if (prevSign != 0 && sign != prevSign)
        ++flips;
      prevSign = sign;
    }

    for (std::size_t k = 0; k < rp.size(); ++k)
    {
      const double s = static_cast<double>(k) * kDs;
      if (s - kArm < -1e-9 || s + kArm > c.length + 1e-9)
        continue;
      const Point a = pointAt(c, s - kArm);
      const Point b = pointAt(c, s);
      const Point d = pointAt(c, s + kArm);
      turns25.push_back(signedTurn(a, b, d));
    }

    for (std::size_t i = 1; i + 1 < c.pts.size(); ++i)
    {
      const double l1 = dist(c.pts[i - 1], c.pts[i]);
      const double l2 = dist(c.pts[i], c.pts[i + 1]);
      if (l1 > kStick || l2 > kStick)
        m.maxStickTurn = std::max(
            m.maxStickTurn, std::fabs(signedTurn(c.pts[i - 1], c.pts[i], c.pts[i + 1])));
    }
  }

  std::vector<double> abs10;
  abs10.reserve(turns10.size());
  for (const double t : turns10)
  {
    abs10.push_back(std::fabs(t));
    if (std::fabs(t) > 50.0)
      ++m.spikes50;
  }
  m.maxTurn10 = abs10.empty() ? 0.0 : *std::max_element(abs10.begin(), abs10.end());
  m.p99Turn10 = percentile(abs10, 0.99);

  for (const double t : turns25)
    m.maxTurn25 = std::max(m.maxTurn25, std::fabs(t));

  if (m.totalLengthM > 1e-9)
  {
    m.wiggleKm = static_cast<double>(flips) / (m.totalLengthM / 1000.0);
    m.bendEnergy = (bendSum / m.totalLengthM) * 1e4;
  }
  return m;
}

// Raw segment lengths meeting at the raw vertex nearest to arclength s.
void rawSegmentsAround(const Chain &c, double s, double &prevM, double &nextM)
{
  const std::size_t n = c.cum.size();
  std::size_t j =
      static_cast<std::size_t>(std::lower_bound(c.cum.begin(), c.cum.end(), s) - c.cum.begin());
  j = std::min(std::max<std::size_t>(j, 1), n - 2);
  if (j > 1 && std::fabs(c.cum[j - 1] - s) < std::fabs(c.cum[j] - s))
    --j;
  prevM = c.cum[j] - c.cum[j - 1];
  nextM = c.cum[j + 1] - c.cum[j];
}

void collectWorstTurns(const std::vector<Segment> &segs, const std::string &file,
                       std::vector<TurnHit> &hits)
{
  const std::vector<Chain> chains = stitch(segs);
  for (std::size_t ci = 0; ci < chains.size(); ++ci)
  {
    const Chain &c = chains[ci];
    if (c.pts.size() < 3)
      continue;
    const std::vector<Point> rp = resample(c, kDs);
    for (std::size_t k = 1; k + 1 < rp.size(); ++k)
    {
      const double t = signedTurn(rp[k - 1], rp[k], rp[k + 1]);
      if (std::fabs(t) <= kWorstTurnDeg)
        continue;
      TurnHit h;
      h.file = file;
      h.chain = static_cast<int>(ci);
      h.at = rp[k];
      h.turnDeg = t;
      rawSegmentsAround(c, static_cast<double>(k) * kDs, h.segPrevM, h.segNextM);
      hits.push_back(h);
    }
  }
}

bool worstFirst(const TurnHit &a, const TurnHit &b)
{
  if (std::fabs(a.turnDeg) != std::fabs(b.turnDeg))
    return std::fabs(a.turnDeg) > std::fabs(b.turnDeg);
  if (a.file != b.file)
    return a.file < b.file;
  if (a.chain != b.chain)
    return a.chain < b.chain;
  return a.at.x < b.at.x || (a.at.x == b.at.x && a.at.y < b.at.y);
}

Gate evaluateGate(const Metrics &ref, const Metrics &rec)
{
  Gate g;
  if (ref.wiggleKm > 1e-9)
    g.wiggleRatio = rec.wiggleKm / ref.wiggleKm;
  else
    g.wiggleRatio = rec.wiggleKm > 1e-9 ? 1e9 : 1.0;

  if (ref.bendEnergy > 1e-12)
    g.energyRatio = rec.bendEnergy / ref.bendEnergy;
  else
    g.energyRatio = rec.bendEnergy > 1e-12 ? 1e9 : 1.0;

  g.fail = (rec.spikes50 > ref.spikes50 + 2) ||
           (rec.maxTurn10 > std::max(60.0, ref.maxTurn10 + 15.0)) ||
           (rec.maxTurn3 > std::max(65.0, 1.4 * ref.maxTurn3)) ||
           (g.wiggleRatio > 1.6) || (rec.maxStickTurn > 50.0);
  return g;
}

bool readPlot(const std::string &path, std::vector<std::pair<std::string, std::vector<Segment>>> &groups)
{
  std::ifstream in(path);
  if (!in)
    return false;
  std::map<std::string, std::size_t> index;
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream ss(line);
    std::string plan;
    std::string label;
    double x1 = 0.0;
    double y1 = 0.0;
    double x2 = 0.0;
    double y2 = 0.0;
    if (!(ss >> plan))
      continue;
    if (plan != "PLAN")
      continue;
    if (!(ss >> label >> x1 >> y1 >> x2 >> y2))
      continue;
    auto it = index.find(label);
    if (it == index.end())
    {
      index[label] = groups.size();
      groups.push_back({label, {}});
    }
    groups[index[label]].second.push_back({x1, y1, x2, y2});
  }
  return true;
}

std::string baseName(const std::string &path)
{
  const std::size_t pos = path.find_last_of("/\\");
  return pos == std::string::npos ? path : path.substr(pos + 1);
}

std::string formatRow(const std::string &file, const std::string &label, const Metrics &m,
                      double wiggleRatio, double energyRatio, const std::string &gate)
{
  char buf[512];
  std::snprintf(buf, sizeof buf,
                "%-26s %-6s %9.2f %9.2f %8d %9.2f %9.2f %10.3f %12.4f %9.2f %9.2f %11.2f %11.3f %11.3f  %s",
                file.c_str(), label.c_str(), m.maxTurn10, m.p99Turn10, m.spikes50,
                m.maxTurn25, m.maxTurn3, m.wiggleKm, m.bendEnergy, m.maxSegM, m.p95SegM,
                m.maxStickTurn, wiggleRatio, energyRatio, gate.c_str());
  return std::string(buf);
}

std::string header()
{
  char buf[512];
  std::snprintf(buf, sizeof buf,
                "%-26s %-6s %9s %9s %8s %9s %9s %10s %12s %9s %9s %11s %11s %11s  %s",
                "file", "label", "maxTurn10", "p99Turn10", "spikes50", "maxTurn25",
                "maxTurn3", "wiggleKm", "bendEnergy", "maxSegM", "p95SegM", "maxStickTurn",
                "wiggleRatio", "energyRatio", "gate");
  return std::string(buf);
}

std::string worstHeader()
{
  char buf[512];
  std::snprintf(buf, sizeof buf, "%-26s %6s %11s %11s %9s %9s %9s", "file", "poly", "x_m", "y_m",
                "turn10_deg", "segPrev_m", "segNext_m");
  return std::string(buf);
}

std::string formatWorst(const TurnHit &h)
{
  char buf[512];
  std::snprintf(buf, sizeof buf, "%-26s %6d %11.3f %11.3f %9.2f %9.2f %9.2f", h.file.c_str(),
                h.chain, h.at.x, h.at.y, std::fabs(h.turnDeg), h.segPrevM, h.segNextM);
  return std::string(buf);
}

std::vector<Segment> filterByRefBbox(const std::vector<Segment> &segs,
                                     const std::vector<Segment> &refSegs, double padM)
{
  if (refSegs.empty())
    return segs;
  double x0 = 1e18, x1 = -1e18, y0 = 1e18, y1 = -1e18;
  for (const Segment &s : refSegs)
  {
    x0 = std::min({x0, s.x1, s.x2});
    x1 = std::max({x1, s.x1, s.x2});
    y0 = std::min({y0, s.y1, s.y2});
    y1 = std::max({y1, s.y1, s.y2});
  }
  x0 -= padM;
  x1 += padM;
  y0 -= padM;
  y1 += padM;
  std::vector<Segment> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    if (s.x1 >= x0 && s.x1 <= x1 && s.x2 >= x0 && s.x2 <= x1 &&
        s.y1 >= y0 && s.y1 <= y1 && s.y2 >= y0 && s.y2 <= y1)
      out.push_back(s);
  }
  return out;
}

bool analyzeFile(const std::string &path, std::vector<std::string> &lines, int &failures,
                 std::vector<TurnHit> *worstHits, bool refBboxFilter)
{
  std::vector<std::pair<std::string, std::vector<Segment>>> groups;
  if (!readPlot(path, groups))
  {
    std::cerr << "cannot open: " << path << "\n";
    return false;
  }
  const std::string file = baseName(path);
  const std::vector<Segment> *refSegs = nullptr;
  for (const auto &g : groups)
  {
    if (g.first == "REF")
    {
      refSegs = &g.second;
      break;
    }
  }

  Metrics refMetrics;
  if (refSegs != nullptr)
  {
    refMetrics = analyze(*refSegs);
    lines.push_back(formatRow(file, "REF", refMetrics, 1.0, 1.0, "REF"));
  }

  for (const auto &g : groups)
  {
    if (g.first == "REF")
      continue;
    const std::vector<Segment> filtered =
        (refBboxFilter && g.first == "RECON" && refSegs != nullptr)
            ? filterByRefBbox(g.second, *refSegs, 500.0)
            : g.second;
    const Metrics m = analyze(filtered);
    if (worstHits != nullptr && g.first == "RECON")
      collectWorstTurns(filtered, file, *worstHits);
    if (refSegs != nullptr)
    {
      const Gate gate = evaluateGate(refMetrics, m);
      if (gate.fail)
        ++failures;
      lines.push_back(formatRow(file, g.first, m, gate.wiggleRatio, gate.energyRatio,
                                gate.fail ? "FAIL" : "PASS"));
    }
    else
    {
      lines.push_back(formatRow(file, g.first, m, 1.0, 1.0, "-"));
    }
  }
  return true;
}

std::vector<Segment> makeArc()
{
  std::vector<Segment> v;
  const int n = 72;
  const double r = 200.0;
  for (int i = 0; i < n; ++i)
  {
    const double a0 = (kPi * 0.5) * i / n;
    const double a1 = (kPi * 0.5) * (i + 1) / n;
    v.push_back({r * std::cos(a0), r * std::sin(a0), r * std::cos(a1), r * std::sin(a1)});
  }
  return v;
}

std::vector<Segment> makeSawtooth()
{
  std::vector<Segment> v;
  Point p{0.0, 0.0};
  const int n = 60;
  const double len = 10.0;
  for (int i = 0; i < n; ++i)
  {
    const double ang = (i % 2 == 0 ? 20.0 : -20.0) * kDeg2Rad;
    const Point q{p.x + len * std::cos(ang), p.y + len * std::sin(ang)};
    v.push_back({p.x, p.y, q.x, q.y});
    p = q;
  }
  return v;
}

std::vector<Segment> makeBend(double turnDeg)
{
  const Point a{0.0, 0.0};
  const Point b{300.0, 0.0};
  const double ang = turnDeg * kDeg2Rad;
  const Point c{b.x + 300.0 * std::cos(ang), b.y + 300.0 * std::sin(ang)};
  return {{a.x, a.y, b.x, b.y}, {b.x, b.y, c.x, c.y}};
}

// An 8 m wide Z-step: two opposite 90 deg turns 8 m apart on otherwise straight
// arms. Arm lengths put the first corner on a 3 m sample whether the chain is
// stitched forwards or backwards, so maxTurn3 sees the full 90 deg turn while
// the 10 m resample steps over both corners and records only a shallow turn.
std::vector<Segment> makeZStep()
{
  const double inLen = 297.0;  // 297 mod 3 == 0, 297 mod 10 != 0
  const double outLen = 298.0; // 298 + 8 = 306 mod 3 == 0
  const double step = 8.0;
  const Point a{-inLen, 0.0};
  const Point b{0.0, 0.0};
  const Point c{0.0, step};
  const Point d{outLen, step};
  return {{a.x, a.y, b.x, b.y}, {b.x, b.y, c.x, c.y}, {c.x, c.y, d.x, d.y}};
}

int runSelfTest()
{
  int errors = 0;
  auto expect = [&](bool ok, const char *what) {
    std::printf("[%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
      ++errors;
  };

  const Metrics arc = analyze(makeArc());
  expect(arc.spikes50 == 0, "smooth arc: 0 spikes");
  expect(arc.wiggleKm < 1e-9, "smooth arc: 0 wiggle");
  expect(!evaluateGate(arc, arc).fail, "smooth arc: PASS gate");

  const Metrics saw = analyze(makeSawtooth());
  expect(saw.wiggleKm > 5.0, "sawtooth: high wiggleKm");
  expect(saw.bendEnergy > 10.0, "sawtooth: high bend energy");

  const Metrics spike = analyze(makeBend(75.0));
  expect(spike.spikes50 >= 1, "75 deg spike: spikes50 >= 1");
  expect(evaluateGate(arc, spike).fail, "75 deg spike: FAIL gate");

  const Metrics sticks = analyze(makeBend(60.0));
  expect(std::fabs(sticks.maxStickTurn - 60.0) < 1e-6, "two 300 m sticks: maxStickTurn = 60");
  expect(evaluateGate(arc, sticks).fail, "two 300 m sticks: FAIL gate");

  std::vector<TurnHit> hits;
  collectWorstTurns(makeBend(60.0), "bend60", hits);
  expect(hits.size() == 1, "bend 60: one turn10 above 40 deg");
  if (hits.size() == 1)
  {
    expect(std::fabs(hits[0].turnDeg - 60.0) < 1e-6, "bend 60: hit turn = 60 deg");
    expect(std::fabs(hits[0].segPrevM - 300.0) < 1e-6 && std::fabs(hits[0].segNextM - 300.0) < 1e-6,
           "bend 60: adjacent raw segments = 300 m");
  }

  hits.clear();
  collectWorstTurns(makeBend(35.0), "bend35", hits);
  expect(hits.empty(), "bend 35: no turn10 above 40 deg");

  const Metrics zstep = analyze(makeZStep());
  expect(zstep.maxTurn3 > 75.0, "8 m Z-step: maxTurn3 > 75 deg");
  expect(zstep.maxTurn3 > zstep.maxTurn10,
         "8 m Z-step: maxTurn3 exceeds maxTurn10");

  std::printf("selftest: %s (%d error%s)\n", errors == 0 ? "PASS" : "FAIL", errors,
              errors == 1 ? "" : "s");
  return errors == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char **argv)
{
  std::vector<std::string> files;
  std::string outPath;
  bool selftest = false;
  bool refBboxFilter = false;
  std::size_t worstN = 0;
  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    if (a == "--selftest")
    {
      selftest = true;
    }
    else if (a == "--ref-bbox")
    {
      refBboxFilter = true;
    }
    else if (a == "--out" && i + 1 < argc)
    {
      outPath = argv[++i];
    }
    else if (a == "--worst")
    {
      if (i + 1 >= argc)
      {
        std::cerr << "--worst needs a count\n";
        return 1;
      }
      const std::string v = argv[++i];
      char *end = nullptr;
      const long n = std::strtol(v.c_str(), &end, 10);
      if (end == v.c_str() || *end != '\0' || n < 0)
      {
        std::cerr << "bad --worst count: " << v << "\n";
        return 1;
      }
      worstN = static_cast<std::size_t>(n);
    }
    else
    {
      files.push_back(a);
    }
  }

  if (selftest)
    return runSelfTest();

  if (files.empty())
  {
    std::cerr << "usage: iso_quality [--out report.txt] [--worst N] file.plot ...\n"
                 "       iso_quality --selftest\n";
    return 1;
  }

  std::vector<std::string> lines;
  std::vector<TurnHit> worstHits;
  lines.push_back("iso_quality: ds=10 m, arm=25 m, stitch tol=1e-3 m, stick=100 m");
  lines.push_back(header());
  int failures = 0;
  int analyzed = 0;
  for (const std::string &f : files)
  {
    if (analyzeFile(f, lines, failures, worstN > 0 ? &worstHits : nullptr, refBboxFilter))
      ++analyzed;
  }
  lines.push_back("files=" + std::to_string(analyzed) + " failures=" + std::to_string(failures));

  if (worstN > 0)
  {
    std::sort(worstHits.begin(), worstHits.end(), worstFirst);
    const std::size_t shown = std::min(worstN, worstHits.size());
    lines.push_back("worst turn10 on RECON (|angle| > 40 deg), top " + std::to_string(shown) +
                    " of " + std::to_string(worstHits.size()) + ":");
    lines.push_back(worstHeader());
    for (std::size_t i = 0; i < shown; ++i)
      lines.push_back(formatWorst(worstHits[i]));
    if (shown == 0)
      lines.push_back("  (none)");
  }

  for (const std::string &line : lines)
    std::cout << line << "\n";

  if (!outPath.empty())
  {
    std::ofstream out(outPath);
    if (!out)
    {
      std::cerr << "cannot write: " << outPath << "\n";
      return 1;
    }
    for (const std::string &line : lines)
      out << line << "\n";
  }
  return analyzed > 0 ? 0 : 1;
}
