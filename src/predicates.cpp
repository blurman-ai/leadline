#include "predicates.h"

#include <algorithm>
#include <array>
#include <cstdint>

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

using WideLimbs = std::array<std::uint64_t, 4>;

// Signed 256-bit integer in sign-magnitude form. Delaunay super-vertices can be farther away than
// the input grid range; this keeps incircle exact there without floating-point predicates.
struct WideInt
{
  WideLimbs mag{};
  bool negative = false;
};

bool wideIsZero(const WideInt &v) { return v.mag[0] == 0 && v.mag[1] == 0 && v.mag[2] == 0 && v.mag[3] == 0; }

WideInt wideNormalize(WideInt v)
{
  if (wideIsZero(v))
  {
    v.negative = false;
  }
  return v;
}

WideInt wideFromInt64(std::int64_t x)
{
  WideInt out;
  out.negative = x < 0;
  out.mag[0] = out.negative ? static_cast<std::uint64_t>(-(x + 1)) + 1 : static_cast<std::uint64_t>(x);
  return out;
}

int wideCompareMag(const WideLimbs &a, const WideLimbs &b)
{
  for (int i = 3; i >= 0; --i)
  {
    if (a[static_cast<std::size_t>(i)] != b[static_cast<std::size_t>(i)])
    {
      return a[static_cast<std::size_t>(i)] < b[static_cast<std::size_t>(i)] ? -1 : 1;
    }
  }
  return 0;
}

WideLimbs wideAddMag(const WideLimbs &a, const WideLimbs &b)
{
  WideLimbs out{};
  std::uint64_t carry = 0;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    const unsigned __int128 sum = static_cast<unsigned __int128>(a[i]) + b[i] + carry;
    out[i] = static_cast<std::uint64_t>(sum);
    carry = static_cast<std::uint64_t>(sum >> 64);
  }
  return out;
}

WideLimbs wideSubMag(const WideLimbs &a, const WideLimbs &b) // requires a >= b
{
  WideLimbs out{};
  std::uint64_t borrow = 0;
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    const unsigned __int128 av = a[i];
    const unsigned __int128 bv = static_cast<unsigned __int128>(b[i]) + borrow;
    out[i] = static_cast<std::uint64_t>(av - bv);
    borrow = av < bv ? 1 : 0;
  }
  return out;
}

WideLimbs wideMulMag(const WideLimbs &a, const WideLimbs &b)
{
  WideLimbs out{};
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    std::uint64_t carry = 0;
    for (std::size_t j = 0; j + i < out.size(); ++j)
    {
      const unsigned __int128 cur =
          static_cast<unsigned __int128>(out[i + j]) + static_cast<unsigned __int128>(a[i]) * b[j] + carry;
      out[i + j] = static_cast<std::uint64_t>(cur);
      carry = static_cast<std::uint64_t>(cur >> 64);
    }
  }
  return out;
}

WideInt wideAdd(const WideInt &a, const WideInt &b)
{
  WideInt out;
  if (a.negative == b.negative)
  {
    out.mag = wideAddMag(a.mag, b.mag);
    out.negative = a.negative;
    return wideNormalize(out);
  }
  const int cmp = wideCompareMag(a.mag, b.mag);
  if (cmp == 0)
  {
    return out;
  }
  out.mag = cmp > 0 ? wideSubMag(a.mag, b.mag) : wideSubMag(b.mag, a.mag);
  out.negative = cmp > 0 ? a.negative : b.negative;
  return wideNormalize(out);
}

WideInt wideSub(const WideInt &a, const WideInt &b)
{
  WideInt nb = b;
  if (!wideIsZero(nb))
  {
    nb.negative = !nb.negative;
  }
  return wideAdd(a, nb);
}

WideInt wideMul(const WideInt &a, const WideInt &b)
{
  WideInt out;
  out.mag = wideMulMag(a.mag, b.mag);
  out.negative = a.negative != b.negative;
  return wideNormalize(out);
}

int wideSign(const WideInt &v)
{
  if (wideIsZero(v))
  {
    return 0;
  }
  return v.negative ? -1 : 1;
}

WideInt wideDiff(std::int64_t a, std::int64_t b) { return wideSub(wideFromInt64(a), wideFromInt64(b)); }

// The incircle fast path is exact when one bounding-box side of the four points is at most 2^30:
// the determinant's worst term then stays below 2^124, with margin inside signed __int128.
bool fitsFastIncircle(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const std::int64_t minX = std::min(std::min(a.x, b.x), std::min(c.x, d.x));
  const std::int64_t maxX = std::max(std::max(a.x, b.x), std::max(c.x, d.x));
  const std::int64_t minY = std::min(std::min(a.y, b.y), std::min(c.y, d.y));
  const std::int64_t maxY = std::max(std::max(a.y, b.y), std::max(c.y, d.y));
  const unsigned __int128 spanX =
      static_cast<unsigned __int128>(static_cast<std::uint64_t>(maxX)) - static_cast<std::uint64_t>(minX);
  const unsigned __int128 spanY =
      static_cast<unsigned __int128>(static_cast<std::uint64_t>(maxY)) - static_cast<std::uint64_t>(minY);
  return spanX <= (static_cast<unsigned __int128>(1) << 30) && spanY <= (static_cast<unsigned __int128>(1) << 30);
}

int wideInCircle(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const WideInt adx = wideDiff(a.x, d.x);
  const WideInt ady = wideDiff(a.y, d.y);
  const WideInt bdx = wideDiff(b.x, d.x);
  const WideInt bdy = wideDiff(b.y, d.y);
  const WideInt cdx = wideDiff(c.x, d.x);
  const WideInt cdy = wideDiff(c.y, d.y);
  const WideInt ad2 = wideAdd(wideMul(adx, adx), wideMul(ady, ady));
  const WideInt bd2 = wideAdd(wideMul(bdx, bdx), wideMul(bdy, bdy));
  const WideInt cd2 = wideAdd(wideMul(cdx, cdx), wideMul(cdy, cdy));
  const WideInt t1 = wideMul(adx, wideSub(wideMul(bdy, cd2), wideMul(bd2, cdy)));
  const WideInt t2 = wideMul(ady, wideSub(wideMul(bdx, cd2), wideMul(bd2, cdx)));
  const WideInt t3 = wideMul(ad2, wideSub(wideMul(bdx, cdy), wideMul(bdy, cdx)));
  return wideSign(wideAdd(wideSub(t1, t2), t3));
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
  if (!fitsFastIncircle(a, b, c, d))
  {
    return wideInCircle(a, b, c, d);
  }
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
