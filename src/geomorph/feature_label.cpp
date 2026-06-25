#include "geomorph/feature_label.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "geomorph/corridor.h"
#include "geomorph/curvature.h"
#include "geomorph/slope.h"

namespace leadline
{

namespace
{

bool faceIsFlat(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const double za = tin.depth[static_cast<std::size_t>(t.a)];
  return za == tin.depth[static_cast<std::size_t>(t.b)] && za == tin.depth[static_cast<std::size_t>(t.c)];
}

bool faceTouchesHull(const Dcel &dcel, int face)
{
  const int base = 3 * face;
  if (base < 0 || base + 2 >= static_cast<int>(dcel.halfEdges.size()))
  {
    return true;
  }
  for (int i = 0; i < 3; ++i)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(base + i)].twin < 0)
    {
      return true;
    }
  }
  return false;
}

struct MeshBounds
{
  double minX, maxX, minY, maxY;
};

MeshBounds meshBounds(const TinField &tin)
{
  const Point &first = tin.ct.mesh.vertices.front();
  MeshBounds b{static_cast<double>(first.x), static_cast<double>(first.x), static_cast<double>(first.y),
               static_cast<double>(first.y)};
  for (const Point &p : tin.ct.mesh.vertices)
  {
    b.minX = std::min(b.minX, static_cast<double>(p.x));
    b.maxX = std::max(b.maxX, static_cast<double>(p.x));
    b.minY = std::min(b.minY, static_cast<double>(p.y));
    b.maxY = std::max(b.maxY, static_cast<double>(p.y));
  }
  return b;
}

bool faceTouchesTinFrame(const TinField &tin, int face)
{
  if (tin.ct.mesh.vertices.empty())
  {
    return true;
  }
  const MeshBounds b = meshBounds(tin);
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const double span = std::max(b.maxX - b.minX, b.maxY - b.minY);
  const double eps = std::max(1e-9, span * 1e-9);
  for (const int vi : {t.a, t.b, t.c})
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
    const double x = static_cast<double>(p.x);
    const double y = static_cast<double>(p.y);
    if (std::fabs(x - b.minX) <= eps || std::fabs(x - b.maxX) <= eps || std::fabs(y - b.minY) <= eps ||
        std::fabs(y - b.maxY) <= eps)
    {
      return true;
    }
  }
  return false;
}

bool isClassifiableFace(const FeatureLabelView &view, int face)
{
  if (face < 0 || face >= static_cast<int>(view.tin.ct.mesh.triangles.size()))
  {
    return false;
  }
  return !faceTouchesHull(view.dcel, face) && !faceTouchesTinFrame(view.tin, face);
}

// Коридор-метка -> фича: канал/яма напрямую; банка — по кривизне ИЛИ membership; выпуклый вытянутый
// коридор с слабой membership -> гребень. Unknown = коридор не решил, падаем в flat/slope у вызывающего.
BathyFeature corridorFeature(Corridor c, double bankMu)
{
  if (c == Corridor::Channel)
  {
    return BathyFeature::Channel;
  }
  if (c == Corridor::Pit) // вогнуто во все стороны -> замкнутая котловина (а не русло)
  {
    return BathyFeature::Pit;
  }
  if (c == Corridor::Bank || bankMu >= 0.85 || (c == Corridor::Ridge && bankMu >= 0.7))
  {
    return BathyFeature::Bank; // замкнутая мель по кривизне ИЛИ подтверждённая membership
  }
  return c == Corridor::Ridge ? BathyFeature::Ridge : BathyFeature::Unknown;
}

} // namespace

const char *featureName(BathyFeature f)
{
  switch (f)
  {
  case BathyFeature::Flat:
    return "Flat";
  case BathyFeature::Slope:
    return "Slope";
  case BathyFeature::Pit:
    return "Pit";
  case BathyFeature::Bank:
    return "Bank";
  case BathyFeature::Channel:
    return "Channel";
  case BathyFeature::Ridge:
    return "Ridge";
  case BathyFeature::Wall:
    return "Wall";
  case BathyFeature::Unknown:
  default:
    return "Unknown";
  }
}

BathyFeature classifyFace(const FeatureLabelView &view, int face, Point q, BathyFeature bankPitEvidence)
{
  (void)bankPitEvidence; // Legacy bank_lift evidence is not robust enough for the 089 facade.
  if (!isClassifiableFace(view, face))
  {
    return BathyFeature::Unknown;
  }
  const Corridor c = classifyCorridor(CorridorView{view.tin, view.dcel, view.af}, face, q);
  const double bankMu = bankMembershipAt(view.tin, view.dcel, view.af, face, q);
  const BathyFeature cf = corridorFeature(c, bankMu);
  if (cf != BathyFeature::Unknown)
  {
    return cf;
  }
  if (faceIsFlat(view.tin, face))
  {
    return BathyFeature::Flat;
  }
  const FaceSlope s = faceSlope(view.tin, face);
  return std::isfinite(s.aspect) ? BathyFeature::Slope : BathyFeature::Unknown;
}

} // namespace leadline
