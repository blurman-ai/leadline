#include "geomorph/feature_support.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "geomorph/flat_correct.h"
#include "geomorph/thalweg.h"

namespace leadline
{

namespace
{

// Map feature support (slope-INDEPENDENT; S-44 depth-scaled interval + leadline bracket invariant): a
// Channel/Ridge face is vertically supported only if its depth is bracketed by source contours whose
// interval <= this factor x the chart's median inter-contour gap. Relative per chart; tunable.
constexpr double kGapFactor = 4.0;
// Sounding-only support (no source contours): a feature is data-supported if a real sounding lies within
// this factor x the chart's median sounding spacing (Tobler 1987 resolvable ~ 2x spacing + S-44).
constexpr double kSoundingSupportFactor = 2.0;
// Sliver guard: faces below this min internal angle carry no measurable shape (matches surfaceDiagnostics).
constexpr double kSliverMinAngle = 5.0;
constexpr double kDeg = 57.29577951308232; // 180/pi
// Channel/Ridge come from the persistence-cancelled separatrix network (#108); a branch (basin/crest) is
// significant when its persistence >= this fraction of the chart's depth range. Tuned at the /view gate.
constexpr double kPersistenceFrac = 0.05;

double quantile(std::vector<double> v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t i = static_cast<std::size_t>(q * static_cast<double>(v.size() - 1) + 0.5);
  return v[std::min(i, v.size() - 1)];
}

Point faceCentroidGrid(const Stage4Mesh &mesh, int f)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  return Point{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
}

double faceDepthMean(const Stage4Mesh &mesh, int f)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<double> &d = mesh.tin.depth;
  return (d[static_cast<std::size_t>(t.a)] + d[static_cast<std::size_t>(t.b)] + d[static_cast<std::size_t>(t.c)]) / 3.0;
}

double triMinAngleDeg(const Point &a, const Point &b, const Point &c)
{
  const double lab = std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
  const double lbc = std::hypot(static_cast<double>(c.x - b.x), static_cast<double>(c.y - b.y));
  const double lca = std::hypot(static_cast<double>(a.x - c.x), static_cast<double>(a.y - c.y));
  const auto angle = [](double opp, double s1, double s2)
  {
    if (s1 < 1e-9 || s2 < 1e-9)
    {
      return 0.0;
    }
    const double cosv = std::clamp((s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2), -1.0, 1.0);
    return std::acos(cosv) * kDeg;
  };
  return std::min({angle(lab, lca, lbc), angle(lbc, lab, lca), angle(lca, lab, lbc)});
}

// Vertical bracketing gap for depth d: interval between adjacent SOURCE contour levels enclosing d.
// -1 = outside contours (extrapolation, no support).
double bracketGap(const std::vector<double> &lv, double d)
{
  if (lv.empty() || d < lv.front() || d > lv.back())
  {
    return -1.0;
  }
  for (std::size_t i = 1; i < lv.size(); ++i)
  {
    if (d <= lv[i])
    {
      return lv[i] - lv[i - 1];
    }
  }
  return -1.0;
}

// Typical spacing of ORIGINAL soundings (grid): median of nearest-neighbour distances. O(n²), but only for
// sounding-only charts (they are small). 0 if <2 soundings.
double medianSoundingSpacingGrid(const SparseChart &chart)
{
  const std::vector<Sounding> &snd = chart.soundings;
  std::vector<double> nn;
  for (std::size_t i = 0; i < snd.size(); ++i)
  {
    double best = -1.0;
    for (std::size_t j = 0; j < snd.size(); ++j)
    {
      if (i == j)
      {
        continue;
      }
      const double dx = static_cast<double>(snd[i].pos.x - snd[j].pos.x);
      const double dy = static_cast<double>(snd[i].pos.y - snd[j].pos.y);
      best = (best < 0.0) ? dx * dx + dy * dy : std::min(best, dx * dx + dy * dy);
    }
    if (best >= 0.0)
    {
      nn.push_back(std::sqrt(best));
    }
  }
  return nn.empty() ? 0.0 : quantile(nn, 0.5);
}

// Sounding-only fallback: actual sounding within radius (grid) from face centroid — feature rests on
// data, not in interpolated gap (Tobler 1987 / S-44).
bool soundingSupported(const Stage4Mesh &mesh, int f, double radius)
{
  if (radius <= 0.0 || mesh.chart.soundings.empty())
  {
    return false;
  }
  const Point c = faceCentroidGrid(mesh, f);
  const double r2 = radius * radius;
  for (const Sounding &s : mesh.chart.soundings)
  {
    const double dx = static_cast<double>(s.pos.x - c.x);
    const double dy = static_cast<double>(s.pos.y - c.y);
    if (dx * dx + dy * dy <= r2)
    {
      return true;
    }
  }
  return false;
}

double tinDepthRange(const TinField &tin)
{
  if (tin.depth.empty())
  {
    return 0.0;
  }
  const auto mm = std::minmax_element(tin.depth.begin(), tin.depth.end());
  return *mm.second - *mm.first;
}

// Channel/Ridge faces along the #108 persistence-cancelled separatrix network, parallel to tin.triangles. Each
// thalweg/ridge is a vertex path; a face is marked when it is incident to a path vertex (its 1-ring fan) — a
// thin corridor 1-2 faces wide, connected by construction, that replaces the per-face plan-curvature scatter.
std::vector<BathyFeature> networkFaceMarks(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> mark(mesh.tin.ct.mesh.triangles.size(), BathyFeature::Unknown);
  const double minPersistence = kPersistenceFrac * tinDepthRange(mesh.tin);
  for (const SurfacePath &p : persistentNetwork(mesh.tin, mesh.dcel, minPersistence))
  {
    const BathyFeature feat = p.isChannel ? BathyFeature::Channel : BathyFeature::Ridge;
    for (const int v : p.vertices)
    {
      for (const int he : mesh.af.incident[static_cast<std::size_t>(v)])
      {
        mark[static_cast<std::size_t>(he / 3)] = feat;
      }
    }
  }
  return mark;
}

} // namespace

std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> labels;
  const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  // Channel/Ridge are defined by the connected persistence network (#108), NOT per-face plan curvature.
  const std::vector<BathyFeature> netMark = networkFaceMarks(mesh);
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    if (netMark[static_cast<std::size_t>(f)] != BathyFeature::Unknown)
    {
      labels.push_back(netMark[static_cast<std::size_t>(f)]); // face on a thalweg/ridge separatrix
      continue;
    }
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    const Point c{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
    const BathyFeature lab = classifyFace(view, f, c);
    // Corridor Channel/Ridge that the network did not confirm is plan-curvature scatter -> areal background.
    const bool corridorLinear = lab == BathyFeature::Channel || lab == BathyFeature::Ridge;
    labels.push_back(corridorLinear ? (isFlatFace(mesh.tin, f) ? BathyFeature::Flat : BathyFeature::Slope) : lab);
  }
  // No coherence filter: the network is connected by construction, so #103's scatter demotion is obsolete
  // for Channel/Ridge (its removal is #108 commit 3).
  return labels;
}

std::vector<double> chartLevelsUnique(const SparseChart &chart)
{
  std::vector<double> lv;
  for (const Contour &c : chart.contours)
  {
    lv.push_back(c.level);
  }
  std::sort(lv.begin(), lv.end());
  lv.erase(std::unique(lv.begin(), lv.end()), lv.end());
  return lv;
}

Support makeSupport(const Stage4Mesh &mesh, const std::vector<double> &levels)
{
  std::vector<double> gaps;
  for (std::size_t i = 1; i < levels.size(); ++i)
  {
    gaps.push_back(levels[i] - levels[i - 1]);
  }
  const double maxGap = kGapFactor * quantile(gaps, 0.5);
  const double soundingRadius =
      levels.size() < 2 ? kSoundingSupportFactor * medianSoundingSpacingGrid(mesh.chart) : 0.0;
  return Support{levels, maxGap, soundingRadius};
}

bool featureSupported(const Stage4Mesh &mesh, int f, const Support &sup)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  if (triMinAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                     v[static_cast<std::size_t>(t.c)]) < kSliverMinAngle)
  {
    return false;
  }
  if (sup.levels.size() < 2) // <2 levels cannot bracket -> support by sounding density
  {
    return soundingSupported(mesh, f, sup.soundingRadius);
  }
  const double g = bracketGap(sup.levels, faceDepthMean(mesh, f));
  return g >= 0.0 && g <= sup.maxGap;
}

} // namespace leadline
