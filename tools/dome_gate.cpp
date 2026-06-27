// Gate 061 region-lift: CONNECTED bank dome over area of closed isobath vs point-wise per-face bump.
// Analytic bottom lacks closed bank loops (JOURNEY 23/30), so gate builds EXPLICIT closed
// loop (polygon ring) and samples two surfaces on grid:
//   zpoint — point-wise lift: peak only in small vicinity of center (imitates per-face bankDomeAt);
//   zregion — region-dome regionDomeAt: ENTIRE region inside loop lifted connected, smooth to 0 on boundary.
// Writes "# x y zpoint zregion" to stdout; summary (how many grid nodes inside loop lifted) to stderr.
// Logic in C++; plot_dome.py draws.
#include <cmath>
#include <cstdio>
#include <vector>

#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "point.h"

using namespace leadline;

namespace
{
// "Star" ring (irregular closed isobath) around center (500,500), radius 300±oscillation.
std::vector<Point> starRing()
{
  std::vector<Point> r;
  const int k = 16;
  for (int i = 0; i < k; ++i)
  {
    const double a = 2.0 * M_PI * i / k;
    const double rad = 300.0 + 80.0 * std::cos(3.0 * a); // irregular shape
    r.push_back(Point{static_cast<std::int64_t>(500.0 + rad * std::cos(a)),
                      static_cast<std::int64_t>(500.0 + rad * std::sin(a))});
  }
  return r;
}

struct Tally
{
  int inside = 0;
  int region = 0;
  int point = 0;
};

// Immutable sampling context: dome, loop ring, shoal-bias amplitude.
struct Ctx
{
  RegionDome dome;
  std::vector<Point> ring;
  double amp = 0.0;
};

// Sample one node q: print "x y zpoint zregion" + update counters of lifted nodes.
void sampleNode(Point q, const Ctx &c, Tally &tally)
{
  const double level = c.dome.level;
  const bool inside = pointInLoop(c.ring, q);
  // point-wise: peak lifted only near center (imitates single per-face bubble)
  const double dxc = static_cast<double>(q.x - c.dome.center.x);
  const double dyc = static_cast<double>(q.y - c.dome.center.y);
  const double rc = std::sqrt(dxc * dxc + dyc * dyc);
  const double zpoint = (inside && rc < 60.0) ? level - c.amp * (1.0 - rc / 60.0) : level;
  const double zregion = regionDomeAt(c.dome, c.ring, q);
  if (inside)
  {
    ++tally.inside;
    tally.region += zregion < level - 1e-9 ? 1 : 0;
    tally.point += zpoint < level - 1e-9 ? 1 : 0;
  }
  std::printf("%lld %lld %.4f %.4f\n", static_cast<long long>(q.x), static_cast<long long>(q.y), zpoint, zregion);
}
} // namespace

int main()
{
  ContourLoop loop;
  loop.level = 10.0;
  loop.ring = starRing();
  const double amp = 4.0; // shoal-bias: peak 4 m shallower than level 10 → 6 m
  const Ctx c{buildRegionDome(loop, amp), loop.ring, amp};

  std::printf("# x y zpoint zregion\n");
  const int n = 200;
  Tally t;
  for (int j = 0; j <= n; ++j)
  {
    for (int i = 0; i <= n; ++i)
    {
      sampleNode(Point{(1000 * i) / n, (1000 * j) / n}, c, t);
    }
  }
  std::fprintf(stderr,
               "  region-lift: nodes inside loop=%d  lifted by region-dome=%d (%.0f%%)  "
               "by point-wise=%d (%.0f%%)  amp=%.1f m level=%.1f peak=%.1f\n",
               t.inside, t.region, t.inside ? 100.0 * t.region / t.inside : 0.0, t.point,
               t.inside ? 100.0 * t.point / t.inside : 0.0, amp, loop.level, loop.level - amp);
  return 0;
}
