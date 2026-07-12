// CASE1 FIELD EYE (#123): the 22-point battery is a SAMPLE; this walks the WHOLE v2 truth field
// and reports, per route bucket (the Case1 rule's own decision), mean|err| for naive/geo/case1,
// the case1 worst node, and how many nodes case1 is VISIBLY worse than naive on (the worst-case
// guard). Answers the doubt a sample cannot: does case1 approach truth over the whole field and is
// it worse NOWHERE? Logic C++, deterministic; no plotting.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

const char *bucketName(int b)
{
  switch (b)
  {
  case 0:
    return "hss   (slope/strip)";
  case 1:
    return "naive (shoal-anchor)";
  case 2:
    return "naive (flat)";
  case 3:
    return "naive (wall)";
  default:
    return "?";
  }
}

void printRow(int b, const FieldAuditRow &r)
{
  if (r.n == 0)
  {
    return;
  }
  const double inv = 1.0 / r.n;
  std::printf("%-20s n=%6d | naive %.4f geo %.4f case1 %.4f | worstRegr +%.3f @(%.0f,%.0f) t=%.2f nv=%.2f c1=%.2f | "
              "case1>naive(+.25) %d\n",
              bucketName(b), r.n, r.sumAbsNaive * inv, r.sumAbsGeo * inv, r.sumAbsCase1 * inv, r.worstRegr, r.worstX,
              r.worstY, r.worstTruth, r.worstNaive, r.worstCase1, r.worseThanNaive);
}

} // namespace

int main(int argc, char **argv)
{
  const std::string scene = argc > 1 ? argv[1] : "v2";
  const int stride = argc > 2 ? std::atoi(argv[2]) : 3;

  const LabScene sc = buildLabScene(scene);
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};

  const std::array<FieldAuditRow, 4> rows = fieldAudit(env, stride);

  FieldAuditRow all{};
  for (const FieldAuditRow &r : rows)
  {
    all.n += r.n;
    all.sumAbsNaive += r.sumAbsNaive;
    all.sumAbsGeo += r.sumAbsGeo;
    all.sumAbsCase1 += r.sumAbsCase1;
    all.worstRegr = std::max(all.worstRegr, r.worstRegr);
    all.worseThanNaive += r.worseThanNaive;
  }

  std::printf("=== case1 field eye: scene=%s stride=%d (mean|err| m, per Case1 route bucket) ===\n", scene.c_str(),
              stride);
  for (int b = 0; b < 4; ++b)
  {
    printRow(b, rows[static_cast<std::size_t>(b)]);
  }
  const double inv = all.n > 0 ? 1.0 / all.n : 0.0;
  std::printf("%-20s n=%6d | naive %.4f geo %.4f case1 %.4f | worstRegr +%.3f | case1>naive(+.25) %d\n", "TOTAL", all.n,
              all.sumAbsNaive * inv, all.sumAbsGeo * inv, all.sumAbsCase1 * inv, all.worstRegr, all.worseThanNaive);
  return 0;
}
