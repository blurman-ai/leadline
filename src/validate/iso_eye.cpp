#include "validate/iso_eye.h"

#include <cmath>
#include <cstddef>

#include "contour_generalize.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

double polylineLengthM(const std::vector<Point> &poly, double scale)
{
  double lenM = 0.0;
  for (std::size_t i = 0; i + 1 < poly.size(); ++i)
  {
    lenM += std::hypot(static_cast<double>(poly[i + 1].x - poly[i].x), static_cast<double>(poly[i + 1].y - poly[i].y)) /
            scale;
  }
  return lenM;
}

void accumulateTurns(const std::vector<Point> &poly, double &turnSum, int &turnN)
{
  for (std::size_t i = 1; i + 1 < poly.size(); ++i)
  {
    const double a1 =
        std::atan2(static_cast<double>(poly[i].y - poly[i - 1].y), static_cast<double>(poly[i].x - poly[i - 1].x));
    const double a2 =
        std::atan2(static_cast<double>(poly[i + 1].y - poly[i].y), static_cast<double>(poly[i + 1].x - poly[i].x));
    double d = std::fabs(a2 - a1);
    d = d > kPi ? 2.0 * kPi - d : d;
    turnSum += d;
    ++turnN;
  }
}

} // namespace

IsoStats isoStats(const std::vector<Segment> &segs, double scale)
{
  const std::vector<std::vector<Point>> polys = stitchSegments(segs);
  IsoStats st;
  st.components = polys.size();
  double turnSum = 0.0;
  int turnN = 0;
  for (const std::vector<Point> &poly : polys)
  {
    const double lenM = polylineLengthM(poly, scale);
    st.lengthM += lenM;
    st.tiny += lenM < 20.0 ? 1 : 0;
    accumulateTurns(poly, turnSum, turnN);
  }
  st.meanTurnDeg = turnN > 0 ? turnSum / turnN * 180.0 / kPi : 0.0;
  return st;
}

std::vector<Segment> toSegments(const IsoLevel &iso)
{
  std::vector<Segment> out;
  for (const IsoSeg &s : iso.segs)
  {
    const Segment seg{
        Point{static_cast<std::int64_t>(std::llround(s.ax)), static_cast<std::int64_t>(std::llround(s.ay))},
        Point{static_cast<std::int64_t>(std::llround(s.bx)), static_cast<std::int64_t>(std::llround(s.by))}};
    if (!(seg.a == seg.b))
    {
      out.push_back(seg);
    }
  }
  return out;
}

} // namespace leadline
