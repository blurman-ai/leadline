// VERTICAL PROFILE with NORMALS (#123): a cross-section of the seabed along a horizontal cut
// y=const, x in [x0,x1] — the "why is the height THIS" eye (author 2026-07-12: "хочу видеть в разрезе
// вертикального профиля линию, куда вставляется точка, и нормали, и почему именно такая высота").
// For each x-step it prints truth / naive(TIN) / the THREE geomorph estimators (mls, tangent-blend,
// clough-tocher) / the Case1 route char. Then a NORMALS block: every TIN vertex within a y-band of
// the cut, with its depth and its dz/dx gradient (the tangent the estimators read — plotted as a
// short slope tick, the visible "normal/gradient field"). Then an optional INS line marking where a
// probe point is inserted. stdout = columns for tools/plot_profile.py. Deterministic; no plotting.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"

using namespace leadline;

namespace
{

double truthAt(const TruthField &t, double wx, double wy)
{
  const long i = std::lround((wx - t.worldX(0)) / t.dx());
  const long j = std::lround((wy - t.worldY(0)) / t.dy());
  const int ci = static_cast<int>(std::max<long>(0, std::min<long>(i, t.nx() - 1)));
  const int cj = static_cast<int>(std::max<long>(0, std::min<long>(j, t.ny() - 1)));
  return t.at(ci, cj);
}

// One-letter classification = the Case1 route decision: s=slope(hss) b=bank(shoal) p=pit/deep
// (strip-refused) x=bridge f=flat w=wall.
char routeChar(const Case1Route &r)
{
  if (r.wall)
  {
    return 'w';
  }
  if (r.flat)
  {
    return 'f';
  }
  if (r.shoalAnchored)
  {
    return 'b';
  }
  if (r.bridged)
  {
    return 'x';
  }
  return r.hssOk ? 's' : 'p';
}

// geomorphDepthAt reads mesh.af.params.method; toggle it to sample each surface variant from the
// SAME precomputed field (vgrad/dirs are method-independent, computed once in buildAnisoField).
double geoWith(Stage4Mesh &mesh, const WallField &wf, SurfaceMethod m, int f, Point q)
{
  mesh.af.params.method = m;
  return geomorphDepthAt(mesh, wf, f, q);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 5)
  {
    std::fprintf(stderr, "usage: %s <v1|v2> <y> <x0> <x1> [step=4] [xins]\n", argv[0]);
    return 2;
  }
  const std::string scene = argv[1];
  const double y = std::atof(argv[2]);
  const double x0 = std::atof(argv[3]);
  const double x1 = std::atof(argv[4]);
  const double step = argc > 5 ? std::atof(argv[5]) : 4.0;
  const bool haveIns = argc > 6;
  const double xins = haveIns ? std::atof(argv[6]) : 0.0;

  LabScene sc = buildLabScene(scene); // non-const: geoWith toggles af.params.method
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const double scale = sc.mesh.quant.scale();

  std::printf("# x truth naive mls tan ct route  (y=%.1f)\n", y);
  int hint = 0;
  for (double x = x0; x <= x1; x += step)
  {
    const Point q = sc.mesh.quant.toGrid(x, y);
    const int f = locateFace(sc.mesh.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    const double truth = truthAt(sc.truth, x, y);
    const double naive = baryDepth(sc.mesh.tin, f, q);
    const double mls = geoWith(sc.mesh, wf, SurfaceMethod::MlsC0, f, q);
    const double tan = geoWith(sc.mesh, wf, SurfaceMethod::TangentBlend, f, q);
    const double ct = geoWith(sc.mesh, wf, SurfaceMethod::CloughTocher, f, q);
    const Case1Route r = case1Route(env, f, q);
    std::printf("%.1f %.3f %.3f %.3f %.3f %.3f %c\n", x, truth, naive, mls, tan, ct, routeChar(r));
  }

  // Normals/gradient field: the vertices of the faces the cut actually passes through — the nodes
  // that DEFINE the surface along the cut — each with its depth and dz/dx (world, per-metre), the
  // tangent the estimators read. plot_profile.py draws each as a slope tick (the visible normal).
  std::set<int> cutVerts;
  int hv = 0;
  for (double x = x0; x <= x1; x += step * 0.5)
  {
    const int f = locateFace(sc.mesh.dcel, sc.mesh.quant.toGrid(x, y), hv);
    if (f < 0)
    {
      continue;
    }
    hv = f;
    const Triangle &t = sc.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    cutVerts.insert(t.a);
    cutVerts.insert(t.b);
    cutVerts.insert(t.c);
  }
  for (const int v : cutVerts)
  {
    const double xv = sc.mesh.quant.toWorldX(sc.mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)].x);
    if (xv < x0 || xv > x1) // a traversed face may reach a corner outside the cut window — keep it focused
    {
      continue;
    }
    const double zv = sc.mesh.tin.depth[static_cast<std::size_t>(v)];
    const double dzdx = sc.mesh.af.vgrad[static_cast<std::size_t>(v)][0] * scale;
    std::printf("V %.1f %.3f %.4f\n", xv, zv, dzdx);
  }

  if (haveIns)
  {
    const Point q = sc.mesh.quant.toGrid(xins, y);
    const int f = locateFace(sc.mesh.dcel, q, 0);
    if (f >= 0)
    {
      const double truth = truthAt(sc.truth, xins, y);
      const double naive = baryDepth(sc.mesh.tin, f, q);
      const double mls = geoWith(sc.mesh, wf, SurfaceMethod::MlsC0, f, q);
      const double tan = geoWith(sc.mesh, wf, SurfaceMethod::TangentBlend, f, q);
      const double ct = geoWith(sc.mesh, wf, SurfaceMethod::CloughTocher, f, q);
      std::printf("INS %.1f %.3f %.3f %.3f %.3f %.3f\n", xins, truth, naive, mls, tan, ct);
      std::fprintf(stderr, "insertion @(%.1f,%.1f): truth=%.2f naive=%.2f mls=%.2f tan=%.2f ct=%.2f\n", xins, y, truth,
                   naive, mls, tan, ct);
    }
  }
  return 0;
}
