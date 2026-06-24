#include "interpolate/local_quad.h"

#include <cmath>
#include <cstddef>
#include <utility>

namespace leadline
{

namespace
{

using Mat6 = std::array<std::array<double, 6>, 6>;
using Vec6 = std::array<double, 6>;

Vec6 quadBasis(double sx, double sy) { return Vec6{1.0, sx, sy, sx * sx, sx * sy, sy * sy}; }

// Прямой ход Гаусса с частичным выбором; false если плохо обусловлена (caller -> P1).
bool forwardEliminate(Mat6 &m, Vec6 &b)
{
  for (std::size_t col = 0; col < 6; ++col)
  {
    std::size_t piv = col;
    for (std::size_t r = col + 1; r < 6; ++r)
    {
      if (std::fabs(m[r][col]) > std::fabs(m[piv][col]))
      {
        piv = r;
      }
    }
    if (std::fabs(m[piv][col]) < 1e-10) // LSQ-кондиционирование (мало узлов/коллинеарность), не гео-эпсилон
    {
      return false;
    }
    std::swap(m[piv], m[col]);
    std::swap(b[piv], b[col]);
    for (std::size_t r = col + 1; r < 6; ++r)
    {
      const double fr = m[r][col] / m[col][col];
      for (std::size_t c = col; c < 6; ++c)
      {
        m[r][c] -= fr * m[col][c];
      }
      b[r] -= fr * b[col];
    }
  }
  return true;
}

bool solveGauss(Mat6 &m, Vec6 &b, Vec6 &x)
{
  if (!forwardEliminate(m, b))
  {
    return false;
  }
  for (int row = 5; row >= 0; --row)
  {
    const std::size_t r = static_cast<std::size_t>(row);
    double sum = b[r];
    for (std::size_t c = r + 1; c < 6; ++c)
    {
      sum -= m[r][c] * x[c];
    }
    x[r] = sum / m[r][r];
  }
  return true;
}

} // namespace

std::optional<std::array<double, 6>> fitLocalQuad(const TinField &tin, const std::vector<int> &nodes,
                                                  const std::vector<double> &weights, Point q, double h)
{
  if (nodes.size() < 6)
  {
    return std::nullopt;
  }
  Mat6 m{};
  Vec6 b{};
  for (std::size_t n = 0; n < nodes.size(); ++n)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(nodes[n])];
    const double w = weights[n];
    const Vec6 phi = quadBasis(static_cast<double>(p.x - q.x) / h, static_cast<double>(p.y - q.y) / h);
    const double z = tin.depth[static_cast<std::size_t>(nodes[n])];
    for (std::size_t i = 0; i < 6; ++i)
    {
      for (std::size_t k = 0; k < 6; ++k)
      {
        m[i][k] += w * phi[i] * phi[k];
      }
      b[i] += w * z * phi[i];
    }
  }
  Vec6 c{};
  return solveGauss(m, b, c) ? std::optional<Vec6>(c) : std::nullopt;
}

} // namespace leadline
