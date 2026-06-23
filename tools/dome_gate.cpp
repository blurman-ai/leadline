// Гейт 061 region-lift: СВЯЗНЫЙ купол банки над областью замкнутой изобаты vs точечный per-грань бугор.
// На аналитическом дне замкнутых банок-петель нет (JOURNEY 23/30), поэтому гейт строит ЯВНУЮ замкнутую
// петлю (многоугольник-кольцо) и сэмплит две поверхности на сетке:
//   zpoint — точечный подъём: пик только в малой окрестности центра (имитация per-грань bankDomeAt);
//   zregion — region-купол regionDomeAt: связно поднят ВЕСЬ регион внутри петли, гладко к 0 на контуре.
// Пишет "# x y zpoint zregion" в stdout; сводку (сколько узлов сетки внутри петли приподнято) в stderr.
// Логика — C++; рисует plot_dome.py.
#include <cmath>
#include <cstdio>
#include <vector>

#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "point.h"

using namespace leadline;

namespace
{
// Кольцо-«звезда» (неправильная замкнутая изобата) вокруг центра (500,500), радиус 300±колебание.
std::vector<Point> starRing()
{
  std::vector<Point> r;
  const int k = 16;
  for (int i = 0; i < k; ++i)
  {
    const double a = 2.0 * M_PI * i / k;
    const double rad = 300.0 + 80.0 * std::cos(3.0 * a); // неправильная форма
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

// Неизменный контекст сэмплинга: купол, кольцо петли, амплитуда shoal-bias.
struct Ctx
{
  RegionDome dome;
  std::vector<Point> ring;
  double amp = 0.0;
};

// Сэмплить один узел q: печать "x y zpoint zregion" + обновление счётчиков приподнятых узлов.
void sampleNode(Point q, const Ctx &c, Tally &tally)
{
  const double level = c.dome.level;
  const bool inside = pointInLoop(c.ring, q);
  // точечный: поднят только узкий пик у центра (имитация одиночного per-грань пузыря)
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
  const double amp = 4.0; // shoal-bias: пик на 4 м мельче уровня 10 → 6 м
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
               "  region-lift: узлов внутри петли=%d  region-куполом приподнято=%d (%.0f%%)  "
               "точечным=%d (%.0f%%)  amp=%.1fм уровень=%.1f пик=%.1f\n",
               t.inside, t.region, t.inside ? 100.0 * t.region / t.inside : 0.0, t.point,
               t.inside ? 100.0 * t.point / t.inside : 0.0, amp, loop.level, loop.level - amp);
  return 0;
}
