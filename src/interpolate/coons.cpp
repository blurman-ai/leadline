#include "interpolate/coons.h"

#include <array>
#include <cstddef>

#include "interpolate/face_data.h"
#include "interpolate/nielson.h" // edgeHermiteZ — common cubic Hermite brick (don't duplicate)

namespace leadline
{

namespace
{

// Boundary curve of edge (Vi→Vj): cubic Hermite from endpoint depths and tangents g·(Vj−Vi).
double edgeCurve(const FaceData &tr, int i, int j, double t)
{
  const std::size_t si = static_cast<std::size_t>(i);
  const std::size_t sj = static_cast<std::size_t>(j);
  const V2 e = {tr.u[sj].x - tr.u[si].x, tr.u[sj].y - tr.u[si].y};
  const double mi = gdot(tr.g[si], e);
  const double mj = gdot(tr.g[sj], e);
  return edgeHermiteZ(tr.f[si], mi, tr.f[sj], mj, t);
}

// Coons vertex-projector P_k: bilinear blend of two boundary curves of sides incident to vertex k.
// Point q is projected outward from k to "distance" rest=1−b_k; side curves (k→i) and (k→j)
// computed at this parameter and blended by fractions b_i/rest, b_j/rest. On linear data
// edgeCurve is linear (Hermite with exact endpoint derivatives), and bilinear-blend reproduces f(q)
// exactly — foundation of linear-precision of entire Boolean sum.
double projector(const FaceData &tr, const std::array<double, 3> &b, int k)
{
  const int i = (k + 1) % 3;
  const int j = (k + 2) % 3;
  const double bk = b[static_cast<std::size_t>(k)];
  const double bi = b[static_cast<std::size_t>(i)];
  const double bj = b[static_cast<std::size_t>(j)];
  const double rest = 1.0 - bk; // = bi + bj
  if (rest < 1e-12)
  {
    return tr.f[static_cast<std::size_t>(k)]; // at vertex k itself
  }
  const double wi = bi / rest;
  const double wj = bj / rest;
  const double ci = edgeCurve(tr, k, i, rest); // boundary curve of side (k→i) at parameter rest
  const double cj = edgeCurve(tr, k, j, rest); // boundary curve of side (k→j) at parameter rest
  return wi * ci + wj * cj;
}

} // namespace

double coonsAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q)
{
  const FaceData tr = faceData(tin, vgrad, face);
  const std::array<double, 3> b = baryW(tr, {static_cast<double>(q.x), static_cast<double>(q.y)});

  // Bilinearly-blended Coons on triangle as normalized Boolean sum of three vertex-projectors.
  // Blend weights ω_k = b_k(1−b_i)(1−b_j) (PLOS One 2020) — partition of unity, give C0 on boundary and
  // reproduce linear function (linear-precision == P1).
  double num = 0.0;
  double den = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    const double w = b[static_cast<std::size_t>(k)] * (1.0 - b[static_cast<std::size_t>(i)]) *
                     (1.0 - b[static_cast<std::size_t>(j)]);
    num += w * projector(tr, b, k);
    den += w;
  }
  return den > 1e-15 ? num / den : tr.f[0];
}

} // namespace leadline
