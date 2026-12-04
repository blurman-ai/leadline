#include "predicates.h"

namespace leadline
{

namespace
{

// Sign of 128-bit value.
int sign128(__int128 v)
{
  if (v > 0)
  {
    return 1;
  }
  if (v < 0)
  {
    return -1;
  }
  return 0;
}

} // namespace

int orient2d(const Point &a, const Point &b, const Point &c)
{
  const __int128 abx = static_cast<__int128>(b.x) - a.x;
  const __int128 aby = static_cast<__int128>(b.y) - a.y;
  const __int128 acx = static_cast<__int128>(c.x) - a.x;
  const __int128 acy = static_cast<__int128>(c.y) - a.y;
  return sign128(abx * acy - aby * acx);
}

int inCircle(const Point &a, const Point &b, const Point &c, const Point &d)
{
  // 3x3 determinant after shift to d:
  //   | adx ady adx^2+ady^2 |
  //   | bdx bdy bdx^2+bdy^2 |
  //   | cdx cdy cdx^2+cdy^2 |
  const __int128 adx = static_cast<__int128>(a.x) - d.x;
  const __int128 ady = static_cast<__int128>(a.y) - d.y;
  const __int128 bdx = static_cast<__int128>(b.x) - d.x;
  const __int128 bdy = static_cast<__int128>(b.y) - d.y;
  const __int128 cdx = static_cast<__int128>(c.x) - d.x;
  const __int128 cdy = static_cast<__int128>(c.y) - d.y;

  const __int128 ad2 = adx * adx + ady * ady;
  const __int128 bd2 = bdx * bdx + bdy * bdy;
  const __int128 cd2 = cdx * cdx + cdy * cdy;

  const __int128 det = adx * (bdy * cd2 - bd2 * cdy) - ady * (bdx * cd2 - bd2 * cdx) + ad2 * (bdx * cdy - bdy * cdx);
  return sign128(det);
}

bool segProperlyCross(const Point &a, const Point &b, const Point &c, const Point &d)
{
  return orient2d(a, b, c) * orient2d(a, b, d) < 0 && orient2d(c, d, a) * orient2d(c, d, b) < 0;
}

bool strictlyInsideTriangle(const Point &a, const Point &b, const Point &c, const Point &q)
{
  return orient2d(a, b, q) > 0 && orient2d(b, c, q) > 0 && orient2d(c, a, q) > 0;
}

} // namespace leadline
