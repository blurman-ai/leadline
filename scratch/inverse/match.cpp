// Probe #195: longest continuous coincidence between hidden (PLAN REF) and
// reconstructed (PLAN RECON) isobaths at a set of tolerances.
//
// Principle
// ---------
// Both export files contain unordered segments. Segments are assembled into
// chains only through *shared vertices* (coordinates rounded to 0.1 mm), and a
// chain stops at any junction (node degree != 2) or at a component end. Chains
// are therefore never glued across a gap, a different branch, or a loop seam.
//
// For every (REF chain, RECON chain) pair the REF chain is resampled at a fixed
// 0.25 m step. For each sample the closest point on the RECON chain is found,
// giving distance d, RECON arclength t, and the projection point. A run is a
// maximal sample interval with:
//   * d <= tolerance, and
//   * monotone correspondence: t never goes back more than 0.5*step and never
//     jumps forward by more than ds + 2*tolerance (a jump means the nearest
//     point switched to a different branch, so the run stops instead), and
//   * matching arclength: |span(t) - span(s)| <= 2*tolerance (rejects folds),
//   * both run ends are trimmed where the projection saturates at a RECON chain
//     end (a tip 1 m beyond the end of the reconstructed line is not a match).
//
// A run's reported length is match_len = min(REF span, RECON span): the shared
// correspondence length. Runs are ranked by match_len, so a mere tangency
// (long REF span projected onto one RECON point) cannot win.
//
// The probe also re-measures the longest run per tolerance on a finer 0.1 m
// grid and reports the verification max deviation, the worst backward step and
// the worst forward jump excess.
//
// Build:  g++ -std=c++17 -O2 -Wall -Wextra -o probe probe.cpp
// Use:    ./probe data-local/inverse/base.plot [more plots...]
//         ./probe --selftest

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{

struct Pt
{
  double x = 0.0;
  double y = 0.0;
};

struct Seg
{
  Pt a;
  Pt b;
};

struct Chain
{
  std::vector<Pt> pts;
  std::vector<double> s; // cumulative arclength, s[0] = 0

  double length() const { return s.empty() ? 0.0 : s.back(); }
};

struct Opts
{
  std::vector<double> tols{1.0, 2.0, 5.0, 10.0, 25.0, 50.0};
  double step = 0.25;
  double minLen = 5.0;
  int top = 3;
};

using Key = std::pair<long long, long long>;

constexpr double kCoordScale = 10000.0; // files carry 4 decimal places of a metre
constexpr double kInf = std::numeric_limits<double>::infinity();

Key keyOf(const Pt &p)
{
  return {static_cast<long long>(std::llround(p.x * kCoordScale)),
          static_cast<long long>(std::llround(p.y * kCoordScale))};
}

double dist(const Pt &a, const Pt &b)
{
  const double dx = a.x - b.x;
  const double dy = a.y - b.y;
  return std::sqrt(dx * dx + dy * dy);
}

Pt lerp(const Pt &a, const Pt &b, double u) { return {a.x + u * (b.x - a.x), a.y + u * (b.y - a.y)}; }

std::vector<Chain> buildChains(const std::vector<Seg> &segs)
{
  std::map<Key, int> deg;
  std::map<Key, std::vector<std::pair<int, int>>> inc;
  for (int i = 0; i < static_cast<int>(segs.size()); ++i)
  {
    const Key ka = keyOf(segs[i].a);
    const Key kb = keyOf(segs[i].b);
    inc[ka].push_back({i, 0});
    inc[kb].push_back({i, 1});
    ++deg[ka];
    ++deg[kb];
  }

  std::vector<char> used(segs.size(), 0);
  std::vector<Chain> chains;
  auto walk = [&](Key startKey, int startSeg) {
    Chain ch;
    ch.pts.push_back(keyOf(segs[startSeg].a) == startKey ? segs[startSeg].a : segs[startSeg].b);
    Key node = startKey;
    int si = startSeg;
    while (true)
    {
      used[si] = 1;
      const Pt far = keyOf(segs[si].a) == node ? segs[si].b : segs[si].a;
      ch.pts.push_back(far);
      const Key farKey = keyOf(far);
      if (deg[farKey] != 2)
      {
        break; // branch or component end: do not continue into another chain
      }
      int next = -1;
      for (const auto &pr : inc[farKey])
      {
        if (!used[pr.first])
        {
          next = pr.first;
          break;
        }
      }
      if (next < 0)
      {
        break; // closed cycle returned to its seam
      }
      node = farKey;
      si = next;
    }
    chains.push_back(std::move(ch));
  };

  for (const auto &entry : deg)
  {
    if (entry.second == 2)
    {
      continue;
    }
    for (const auto &pr : inc[entry.first])
    {
      if (!used[pr.first])
      {
        walk(entry.first, pr.first);
      }
    }
  }
  for (int i = 0; i < static_cast<int>(segs.size()); ++i)
  {
    if (!used[i])
    {
      walk(keyOf(segs[i].a), i); // remaining closed cycle
    }
  }

  for (auto &ch : chains)
  {
    ch.s.assign(ch.pts.size(), 0.0);
    for (size_t i = 1; i < ch.pts.size(); ++i)
    {
      ch.s[i] = ch.s[i - 1] + dist(ch.pts[i - 1], ch.pts[i]);
    }
  }
  return chains;
}

struct Closest
{
  double d = kInf;
  double t = 0.0;
  Pt q;
};

Closest closestOnChain(const Chain &chain, const Pt &p)
{
  Closest best;
  for (size_t i = 0; i + 1 < chain.pts.size(); ++i)
  {
    const Pt &a = chain.pts[i];
    const Pt &b = chain.pts[i + 1];
    const double vx = b.x - a.x;
    const double vy = b.y - a.y;
    const double len2 = vx * vx + vy * vy;
    double u = 0.0;
    if (len2 > 0.0)
    {
      u = ((p.x - a.x) * vx + (p.y - a.y) * vy) / len2;
      u = std::min(1.0, std::max(0.0, u));
    }
    const Pt q = lerp(a, b, u);
    const double d = dist(p, q);
    if (d < best.d)
    {
      best.d = d;
      best.t = chain.s[i] + u * (chain.s[i + 1] - chain.s[i]);
      best.q = q;
    }
  }
  return best;
}

struct Sample
{
  std::vector<Pt> pts;
  std::vector<double> s;
  std::vector<double> d;
  std::vector<double> t;
  std::vector<Pt> q;
};

Sample sampleChain(const Chain &ref, const Chain &rec, double step)
{
  Sample sm;
  sm.pts.push_back(ref.pts.front());
  sm.s.push_back(0.0);
  for (size_t i = 0; i + 1 < ref.pts.size(); ++i)
  {
    const double segLen = ref.s[i + 1] - ref.s[i];
    const int n = std::max(1, static_cast<int>(std::ceil(segLen / step)));
    for (int k = 1; k <= n; ++k)
    {
      const double u = static_cast<double>(k) / static_cast<double>(n);
      sm.pts.push_back(lerp(ref.pts[i], ref.pts[i + 1], u));
      sm.s.push_back(ref.s[i] + u * segLen);
    }
  }
  sm.d.reserve(sm.pts.size());
  sm.t.reserve(sm.pts.size());
  sm.q.reserve(sm.pts.size());
  for (const Pt &p : sm.pts)
  {
    const Closest c = closestOnChain(rec, p);
    sm.d.push_back(c.d);
    sm.t.push_back(c.t);
    sm.q.push_back(c.q);
  }
  return sm;
}

struct Run
{
  double tol = 0.0;
  double len = 0.0;    // REF arclength span
  double tspan = 0.0;  // RECON arclength span
  double matchLen = 0.0; // min(len, tspan)
  double maxdev = 0.0;
  double meandev = 0.0;
  double s0 = 0.0;
  double s1 = 0.0;
  Pt p0;
  Pt p1;
  Pt q0;
  Pt q1;
  int refChain = -1;
  int recChain = -1;
  bool recReversed = false; // RECON chain sampled opposite to its stored direction
};

std::vector<Run> runsForTolerance(const Sample &sm, const Chain &rec, double tol, double step, double minLen,
                                  int refChain, int recChain)
{
  std::vector<Run> out;
  const double backSlack = std::max(0.05, 0.5 * step);
  const double epsTip = 1e-9;
  const size_t n = sm.pts.size();
  const double recLen = rec.length();

  size_t j = 0;
  while (j < n)
  {
    if (sm.d[j] > tol)
    {
      ++j;
      continue;
    }
    size_t a = j;
    size_t b = j;
    double tmax = sm.t[j];
    for (size_t k = j + 1; k < n; ++k)
    {
      if (sm.d[k] > tol)
      {
        break;
      }
      const double ds = sm.s[k] - sm.s[k - 1];
      const bool branchJump = sm.t[k] > tmax + ds + 2.0 * tol;
      const bool backJump = sm.t[k] < tmax - backSlack;
      if (branchJump || backJump)
      {
        break;
      }
      tmax = std::max(tmax, sm.t[k]);
      b = k;
    }

    // Trim tips where the projection saturates at the end of the RECON chain.
    while (a < b && (sm.t[a] <= epsTip || sm.t[a] >= recLen - epsTip))
    {
      ++a;
    }
    while (b > a && (sm.t[b] <= epsTip || sm.t[b] >= recLen - epsTip))
    {
      --b;
    }
    j = b + 1;

    Run run;
    run.tol = tol;
    run.len = sm.s[b] - sm.s[a];
    run.tspan = sm.t[b] - sm.t[a];
    run.matchLen = std::min(run.len, run.tspan);
    if (run.len <= 0.0 || run.matchLen < minLen)
    {
      continue;
    }
    if (std::fabs(run.tspan - run.len) > 2.0 * tol + 1e-6)
    {
      continue; // fold or tangency: arc lengths do not agree
    }
    run.s0 = sm.s[a];
    run.s1 = sm.s[b];
    run.p0 = sm.pts[a];
    run.p1 = sm.pts[b];
    run.q0 = sm.q[a];
    run.q1 = sm.q[b];
    double dsum = 0.0;
    double dmax = 0.0;
    for (size_t k = a; k <= b; ++k)
    {
      dsum += sm.d[k];
      dmax = std::max(dmax, sm.d[k]);
    }
    run.maxdev = dmax;
    run.meandev = dsum / static_cast<double>(b - a + 1);
    run.refChain = refChain;
    run.recChain = recChain;
    out.push_back(run);
  }
  return out;
}

Pt pointAtArclength(const Chain &chain, double s)
{
  if (chain.pts.empty())
  {
    return {};
  }
  if (s <= 0.0)
  {
    return chain.pts.front();
  }
  if (s >= chain.length())
  {
    return chain.pts.back();
  }
  size_t i = std::upper_bound(chain.s.begin(), chain.s.end(), s) - chain.s.begin();
  if (i == 0)
  {
    i = 1;
  }
  if (i >= chain.pts.size())
  {
    i = chain.pts.size() - 1;
  }
  const double segLen = chain.s[i] - chain.s[i - 1];
  const double u = segLen > 0.0 ? (s - chain.s[i - 1]) / segLen : 0.0;
  return lerp(chain.pts[i - 1], chain.pts[i], u);
}

struct Verify
{
  double maxdev = 0.0;
  double back = 0.0;  // worst backward step of t, m
  double jump = 0.0;  // worst forward jump excess over ds + 2*tol, m
  bool ok = true;
};

Verify verifyRun(const Chain &ref, const Chain &rec, const Run &run, double fineStep)
{
  Verify v;
  const double len = run.s1 - run.s0;
  if (len <= 0.0)
  {
    v.ok = false;
    return v;
  }
  const int n = std::max(2, static_cast<int>(std::ceil(len / fineStep)));
  double prevT = 0.0;
  double prevS = run.s0;
  for (int k = 0; k <= n; ++k)
  {
    const double s = run.s0 + len * static_cast<double>(k) / static_cast<double>(n);
    const Pt p = pointAtArclength(ref, s);
    const Closest c = closestOnChain(rec, p);
    v.maxdev = std::max(v.maxdev, c.d);
    if (k > 0)
    {
      const double ds = s - prevS;
      v.back = std::max(v.back, -(c.t - prevT));
      v.jump = std::max(v.jump, (c.t - prevT) - ds - 2.0 * run.tol);
    }
    prevT = c.t;
    prevS = s;
  }
  v.ok = v.maxdev <= run.tol + 0.25 && v.back <= 0.5 && v.jump <= 0.25;
  return v;
}

struct ParsedPlot
{
  std::string variant;
  std::vector<Seg> ref;
  std::vector<Seg> rec;
};

bool readPlot(const std::string &path, ParsedPlot &plot)
{
  std::ifstream in(path);
  if (!in)
  {
    std::fprintf(stderr, "probe: cannot open %s\n", path.c_str());
    return false;
  }
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream is(line);
    std::string a;
    if (!(is >> a))
    {
      continue;
    }
    if (a == "META")
    {
      std::string token;
      while (is >> token)
      {
        const std::string prefix = "variant=";
        if (token.compare(0, prefix.size(), prefix) == 0)
        {
          plot.variant = token.substr(prefix.size());
        }
      }
      continue;
    }
    if (a != "PLAN")
    {
      continue;
    }
    std::string name;
    Seg seg;
    if (!(is >> name >> seg.a.x >> seg.a.y >> seg.b.x >> seg.b.y))
    {
      continue;
    }
    if (name == "REF")
    {
      plot.ref.push_back(seg);
    }
    else if (name == "RECON")
    {
      plot.rec.push_back(seg);
    }
  }
  return true;
}

struct Pair
{
  int refChain = -1;
  int recChain = -1;
  bool recReversed = false;
  Sample sm;
};

struct Loaded
{
  std::vector<Chain> ref;
  std::vector<Chain> rec;
  std::vector<Chain> recRev; // rec[k] reversed: same geometry, opposite parameter direction
  std::vector<Pair> pairs;
};

Chain reversedChain(const Chain &chain)
{
  Chain rev;
  rev.pts.assign(chain.pts.rbegin(), chain.pts.rend());
  rev.s.assign(rev.pts.size(), 0.0);
  for (size_t i = 1; i < rev.pts.size(); ++i)
  {
    rev.s[i] = rev.s[i - 1] + dist(rev.pts[i - 1], rev.pts[i]);
  }
  return rev;
}

// Total distance the RECON parameter travels backwards / forwards along the REF
// samples. The nearest-point set is identical in both chain directions, so only t
// changes: a chain stored against the REF direction shows back > fwd and must be
// sampled reversed for the monotone-correspondence run detector.
double backwardTravel(const Sample &sm)
{
  double back = 0.0;
  for (size_t i = 1; i < sm.t.size(); ++i)
  {
    back += std::max(0.0, sm.t[i - 1] - sm.t[i]);
  }
  return back;
}

double forwardTravel(const Sample &sm)
{
  double fwd = 0.0;
  for (size_t i = 1; i < sm.t.size(); ++i)
  {
    fwd += std::max(0.0, sm.t[i] - sm.t[i - 1]);
  }
  return fwd;
}

const Chain &recChainFor(const Loaded &loaded, int recChain, bool reversed)
{
  return reversed ? loaded.recRev[recChain] : loaded.rec[recChain];
}

Loaded loadChains(const std::vector<Seg> &refSegs, const std::vector<Seg> &recSegs, double step)
{
  Loaded loaded;
  loaded.ref = buildChains(refSegs);
  loaded.rec = buildChains(recSegs);
  loaded.recRev.reserve(loaded.rec.size());
  for (const Chain &c : loaded.rec)
  {
    loaded.recRev.push_back(reversedChain(c));
  }
  for (int i = 0; i < static_cast<int>(loaded.ref.size()); ++i)
  {
    if (loaded.ref[i].pts.size() < 2)
    {
      continue;
    }
    for (int k = 0; k < static_cast<int>(loaded.rec.size()); ++k)
    {
      if (loaded.rec[k].pts.size() < 2)
      {
        continue;
      }
      Pair pair;
      pair.refChain = i;
      pair.recChain = k;
      pair.sm = sampleChain(loaded.ref[i], loaded.rec[k], step);
      if (backwardTravel(pair.sm) > forwardTravel(pair.sm))
      {
        pair.recReversed = true;
        pair.sm = sampleChain(loaded.ref[i], loaded.recRev[k], step);
      }
      loaded.pairs.push_back(std::move(pair));
    }
  }
  return loaded;
}

std::vector<Run> collectRuns(const Loaded &loaded, double tol, double step, double minLen)
{
  std::vector<Run> runs;
  for (const Pair &pair : loaded.pairs)
  {
    std::vector<Run> r = runsForTolerance(pair.sm, recChainFor(loaded, pair.recChain, pair.recReversed), tol, step,
                                          minLen, pair.refChain, pair.recChain);
    for (Run &run : r)
    {
      run.recReversed = pair.recReversed;
    }
    runs.insert(runs.end(), r.begin(), r.end());
  }
  std::sort(runs.begin(), runs.end(), [](const Run &a, const Run &b) {
    if (a.matchLen != b.matchLen)
    {
      return a.matchLen > b.matchLen;
    }
    return a.len > b.len;
  });
  return runs;
}

void printRun(const Run &run)
{
  std::printf("  match %9.2f m  (REF span %9.2f, RECON span %9.2f)  "
              "REF[%d] (%.4f, %.4f) -> (%.4f, %.4f)  "
              "RECON[%d] (%.4f, %.4f) -> (%.4f, %.4f)  "
              "dev max %.3f mean %.3f\n",
              run.matchLen, run.len, run.tspan, run.refChain, run.p0.x, run.p0.y, run.p1.x, run.p1.y, run.recChain,
              run.q0.x, run.q0.y, run.q1.x, run.q1.y, run.maxdev, run.meandev);
}

void reportFile(const std::string &path, const ParsedPlot &plot, const Opts &opt)
{
  std::printf("\n=== %s  variant=%s  refSegs=%zu recSegs=%zu\n", path.c_str(), plot.variant.c_str(),
              plot.ref.size(), plot.rec.size());
  const Loaded loaded = loadChains(plot.ref, plot.rec, opt.step);
  std::printf("chains: REF %zu", loaded.ref.size());
  for (const Chain &c : loaded.ref)
  {
    std::printf("  [%zu pts %.1f m]", c.pts.size(), c.length());
  }
  std::printf("\n        RECON %zu", loaded.rec.size());
  for (const Chain &c : loaded.rec)
  {
    std::printf("  [%zu pts %.1f m]", c.pts.size(), c.length());
  }
  double refTotal = 0.0;
  for (const Chain &c : loaded.ref)
  {
    refTotal += c.length();
  }
  std::printf("\n");

  for (double tol : opt.tols)
  {
    const std::vector<Run> runs = collectRuns(loaded, tol, opt.step, opt.minLen);
    // Coverage: union of REF intervals of all reported runs, per REF chain.
    double covered = 0.0;
    for (int i = 0; i < static_cast<int>(loaded.ref.size()); ++i)
    {
      std::vector<std::pair<double, double>> iv;
      for (const Run &r : runs)
      {
        if (r.refChain == i)
        {
          iv.push_back({r.s0, r.s1});
        }
      }
      std::sort(iv.begin(), iv.end());
      double cur0 = -1.0;
      double cur1 = -1.0;
      for (const auto &p : iv)
      {
        if (p.first > cur1)
        {
          if (cur1 > cur0)
          {
            covered += cur1 - cur0;
          }
          cur0 = p.first;
          cur1 = p.second;
        }
        else
        {
          cur1 = std::max(cur1, p.second);
        }
      }
      if (cur1 > cur0)
      {
        covered += cur1 - cur0;
      }
    }
    const Run *best = runs.empty() ? nullptr : &runs.front();
    std::printf("\ntol %5.1f m: runs>=%.1fm %zu  covered %.1f m (%.2f%% of REF %.1f m)  longest match %.1f m\n", tol,
                opt.minLen, runs.size(), covered, refTotal > 0.0 ? 100.0 * covered / refTotal : 0.0, refTotal,
                best ? best->matchLen : 0.0);
    const int shown = std::min<int>(opt.top, static_cast<int>(runs.size()));
    for (int i = 0; i < shown; ++i)
    {
      printRun(runs[i]);
    }
    if (best)
    {
      const Verify v =
          verifyRun(loaded.ref[best->refChain], recChainFor(loaded, best->recChain, best->recReversed), *best, 0.1);
      std::printf("  verify longest @0.1m: dev max %.3f, worst backstep %.3f m, worst jump excess %.3f m -> %s\n",
                  v.maxdev, v.back, v.jump, v.ok ? "ok" : "CHECK");
    }
  }
}

// ---------------------------------------------------------------------------
// Self-test: known overlaps, a break that must not be bridged, a hairpin that
// must not be spliced, and a loop tangency that is not a coincident stretch.
// ---------------------------------------------------------------------------

std::vector<Seg> makeLine(double x0, double x1, double y, double dx)
{
  std::vector<Seg> segs;
  for (double x = x0; x < x1 - 1e-9; x += dx)
  {
    const double nx = std::min(x + dx, x1);
    segs.push_back({{x, y}, {nx, y}});
  }
  return segs;
}

struct SelfCheck
{
  int failed = 0;

  void expect(bool cond, const char *what, double got)
  {
    std::printf("  [%s] %s (got %.3f)\n", cond ? "PASS" : "FAIL", what, got);
    if (!cond)
    {
      ++failed;
    }
  }
};

int runSelfTest()
{
  const double step = 0.25;
  const double minLen = 1.0;
  SelfCheck check;

  auto longest = [&](const std::vector<Seg> &ref, const std::vector<Seg> &rec, double tol) {
    const Loaded loaded = loadChains(ref, rec, step);
    const std::vector<Run> runs = collectRuns(loaded, tol, step, minLen);
    return runs;
  };

  std::printf("selftest 1: exact overlap 20..60 on a 0..100 line\n");
  {
    const auto runs = longest(makeLine(0.0, 100.0, 0.0, 10.0), makeLine(20.0, 60.0, 0.0, 10.0), 1.0);
    const double L = runs.empty() ? 0.0 : runs.front().matchLen;
    check.expect(!runs.empty() && L > 39.0 && L < 41.0, "longest match about 40 m", L);
    check.expect(!runs.empty() && std::fabs(runs.front().p0.x - 20.0) < 1.0 &&
                     std::fabs(runs.front().p1.x - 60.0) < 1.0,
                 "run endpoints about x=20 and x=60", runs.empty() ? -1.0 : runs.front().p1.x);
  }

  std::printf("selftest 2: break trap - reconstruction has a 20 m gap (10..40, 60..90)\n");
  {
    std::vector<Seg> rec = makeLine(10.0, 40.0, 0.0, 10.0);
    const std::vector<Seg> second = makeLine(60.0, 90.0, 0.0, 10.0);
    rec.insert(rec.end(), second.begin(), second.end());
    for (double tol : {2.0, 50.0})
    {
      const auto runs = longest(makeLine(0.0, 100.0, 0.0, 10.0), rec, tol);
      const double L = runs.empty() ? 0.0 : runs.front().matchLen;
      int longRuns = 0;
      for (const Run &r : runs)
      {
        if (r.matchLen > 29.0)
        {
          ++longRuns;
        }
      }
      check.expect(L > 28.5 && L < 31.0, tol < 10.0 ? "tol 2: longest piece about 30 m" : "tol 50: still one piece, not 80 m", L);
      check.expect(longRuns == 2, "exactly two pieces above 29 m", static_cast<double>(longRuns));
    }
  }

  std::printf("selftest 3: branch-splice trap - a far detour rejoins the line ahead in parameter\n");
  {
    // Without the forward-jump guard the nearest point would switch from the
    // first leg (t~60) to the last leg (t~70) and report one 100 m run.
    const std::vector<Seg> rec = {{{0.0, 0.0}, {60.0, 0.0}},
                                  {{60.0, 0.0}, {60.0, -10.0}},
                                  {{60.0, -10.0}, {60.0, 0.5}},
                                  {{60.0, 0.5}, {100.0, 0.5}}};
    const auto runs = longest(makeLine(0.0, 100.0, 0.0, 10.0), rec, 1.0);
    const double L = runs.empty() ? 0.0 : runs.front().matchLen;
    check.expect(L > 59.0 && L < 61.0, "longest match about 60 m, not 100", L);
  }

  std::printf("selftest 4: loop tangency - straight line through a circle, tol 2 m\n");
  {
    std::vector<Seg> circle;
    const int n = 128;
    for (int i = 0; i < n; ++i)
    {
      const double a0 = 0.5 * M_PI + 2.0 * M_PI * i / n;
      const double a1 = 0.5 * M_PI + 2.0 * M_PI * (i + 1) / n;
      circle.push_back({{10.0 * std::cos(a0), 10.0 * std::sin(a0)}, {10.0 * std::cos(a1), 10.0 * std::sin(a1)}});
    }
    const auto runs = longest(makeLine(-30.0, 30.0, 0.0, 5.0), circle, 2.0);
    const double L = runs.empty() ? 0.0 : runs.front().matchLen;
    check.expect(L < 1.0, "no coincident stretch (match length < 1 m)", L);
  }

  std::printf("selftest: %s\n", check.failed == 0 ? "ALL PASS" : "FAILURES PRESENT");
  return check.failed == 0 ? 0 : 1;
}

void printUsage(const char *argv0)
{
  std::printf("usage: %s [options] <plot file> [more plot files]\n", argv0);
  std::printf("       %s --selftest\n", argv0);
  std::printf("options:\n");
  std::printf("  --tols=1,2,5,10,25,50   tolerances in metres\n");
  std::printf("  --step=0.25             REF resampling step, metres\n");
  std::printf("  --min-len=5             minimum reported match length, metres\n");
  std::printf("  --top=3                 runs shown per tolerance\n");
}

} // namespace

int main(int argc, char **argv)
{
  Opts opt;
  std::vector<std::string> files;
  bool selftest = false;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--selftest")
    {
      selftest = true;
    }
    else if (arg == "--help" || arg == "-h")
    {
      printUsage(argv[0]);
      return 0;
    }
    else if (arg.compare(0, 7, "--tols=") == 0)
    {
      opt.tols.clear();
      std::istringstream is(arg.substr(7));
      std::string item;
      while (std::getline(is, item, ','))
      {
        opt.tols.push_back(std::stod(item));
      }
    }
    else if (arg.compare(0, 7, "--step=") == 0)
    {
      opt.step = std::stod(arg.substr(7));
    }
    else if (arg.compare(0, 10, "--min-len=") == 0)
    {
      opt.minLen = std::stod(arg.substr(10));
    }
    else if (arg.compare(0, 6, "--top=") == 0)
    {
      opt.top = std::stoi(arg.substr(6));
    }
    else if (!arg.empty() && arg[0] == '-')
    {
      std::fprintf(stderr, "probe: unknown option %s\n", arg.c_str());
      return 2;
    }
    else
    {
      files.push_back(arg);
    }
  }

  if (selftest)
  {
    return runSelfTest();
  }
  if (files.empty())
  {
    printUsage(argv[0]);
    return 2;
  }
  int rc = 0;
  for (const std::string &file : files)
  {
    ParsedPlot plot;
    if (!readPlot(file, plot))
    {
      rc = 1;
      continue;
    }
    if (plot.ref.empty() || plot.rec.empty())
    {
      std::fprintf(stderr, "probe: %s has no PLAN REF / PLAN RECON segments\n", file.c_str());
      rc = 1;
      continue;
    }
    reportFile(file, plot, opt);
  }
  return rc;
}
