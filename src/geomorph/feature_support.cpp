#include "geomorph/feature_support.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "geomorph/feature_coherence.h"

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

// Вертикальный разрыв брэкетинга для глубины d: интервал между соседними ИСХОДНЫМИ уровнями контуров,
// охватывающими d. -1 = за пределами контуров (экстраполяция, поддержки нет).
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

// Типичный шаг ОРИГИНАЛЬНЫХ промеров (grid): медиана nearest-neighbour расстояний. O(n^2), но только для
// sounding-only чартов (они малы). 0, если промеров < 2.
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

// Sounding-only fallback: реальный промер в пределах radius (grid) от центроида грани — фича сидит на
// данных, а не в интерполированном провале (Tobler 1987 / S-44).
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

} // namespace

std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> labels;
  const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    const Point c{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
    labels.push_back(classifyFace(view, f, c));
  }
  // Снять россыпь: пофейсовый corridor шумит на plan-кривизне -> демотировать мелкие/круглые
  // компоненты Channel/Ridge (канал/гребень линейны по определению). См. feature_coherence (#103).
  return coherentFeatureLabels(mesh.tin, mesh.dcel, labels);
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
  if (sup.levels.size() < 2) // <2 уровней нечем брэкетить -> опора по плотности промеров
  {
    return soundingSupported(mesh, f, sup.soundingRadius);
  }
  const double g = bracketGap(sup.levels, faceDepthMean(mesh, f));
  return g >= 0.0 && g <= sup.maxGap;
}

} // namespace leadline
