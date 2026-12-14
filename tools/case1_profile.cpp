// VERTICAL PROFILE with NORMALS (#123): a cross-section of the seabed along a cut — x at fixed y
// (default) or y at fixed x (--axis y, for the across-shore escarpment). The "why is the height
// THIS" eye (author 2026-07-12). For each step it prints truth / naive(TIN) / the THREE geomorph
// estimators (mls, tangent-blend, clough-tocher) / the Case1 route char. Then a NORMALS block: the
// vertices of the faces the cut passes through, each with depth and its along-cut gradient (the
// tangent the estimators read, plotted as a slope tick). Then an optional INS line marking a probe
// insertion, whose stderr readout compares the face corner bracket to the CT control span (does ct's
// overshoot stay INSIDE the corner bracket — where the bracket-based tension is blind to it?).
// stdout = columns for tools/plot_profile.py. Deterministic; no plotting.
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

#include "geomorph/wall_zdouble.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/sample.h"
#include "stage4_sampler.h"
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

// The face corner depth bracket [lo, hi] — the range the bracket-based anti-ring tension keeps CT
// inside. Overshoot OF TRUTH that stays within this bracket is invisible to that tension.
std::array<double, 2> cornerBracket(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const double d0 = tin.depth[static_cast<std::size_t>(t.a)];
  const double d1 = tin.depth[static_cast<std::size_t>(t.b)];
  const double d2 = tin.depth[static_cast<std::size_t>(t.c)];
  return {std::min({d0, d1, d2}), std::max({d0, d1, d2})};
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 5)
  {
    std::fprintf(stderr,
                 "usage: %s <v1|v2> <fixed> <r0> <r1> [step=4] [ins] [--axis x|y]\n"
                 "  axis x (default): cut along x at fixed y=<fixed>; axis y: along y at fixed x=<fixed>\n",
                 argv[0]);
    return 2;
  }
  const std::string scene = argv[1];
  const double fixed = std::atof(argv[2]);
  const double r0 = std::atof(argv[3]);
  const double r1 = std::atof(argv[4]);
  double step = 4.0;
  bool haveIns = false;
  double ins = 0.0;
  char axis = 'x';
  int npos = 0; // positional args after r1: [step] then [ins]; --axis consumes its value
  for (int i = 5; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--axis" && i + 1 < argc)
    {
      axis = argv[++i][0];
    }
    else if (npos++ == 0)
    {
      step = std::atof(argv[i]);
    }
    else
    {
      haveIns = true;
      ins = std::atof(argv[i]);
    }
  }

  LabScene sc = buildLabScene(scene); // non-const: geoWith toggles af.params.method
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const int gc = axis == 'y' ? 1 : 0; // gradient component along the cut
  // 135: the along-cut world gradient uses the scale of the CUT axis (dz/dy->scaleY, dz/dx->scaleX).
  const double scale = axis == 'y' ? sc.mesh.quant.scaleY() : sc.mesh.quant.scaleX();

  auto mkq = [&](double t) { return axis == 'y' ? sc.mesh.quant.toGrid(fixed, t) : sc.mesh.quant.toGrid(t, fixed); };
  auto truthT = [&](double t) { return axis == 'y' ? truthAt(sc.truth, fixed, t) : truthAt(sc.truth, t, fixed); };
  auto vary = [&](const Point &p) { return axis == 'y' ? sc.mesh.quant.toWorldY(p.y) : sc.mesh.quant.toWorldX(p.x); };

  std::printf("# t truth naive mls tan ct route  (axis=%c fixed=%.1f)\n", axis, fixed);
  int hint = 0;
  for (double t = r0; t <= r1; t += step)
  {
    const Point q = mkq(t);
    const int f = locateFace(sc.mesh.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    const double truth = truthT(t);
    const double naive = baryDepth(sc.mesh.tin, f, q);
    const double mls = geoWith(sc.mesh, wf, SurfaceMethod::MlsC0, f, q);
    const double tan = geoWith(sc.mesh, wf, SurfaceMethod::TangentBlend, f, q);
    const double ct = geoWith(sc.mesh, wf, SurfaceMethod::CloughTocher, f, q);
    const Case1Route r = case1Route(env, f, q);
    std::printf("%.1f %.3f %.3f %.3f %.3f %.3f %c\n", t, truth, naive, mls, tan, ct, routeChar(r));
  }

  // Normals: the vertices of the faces the cut passes through — the nodes that DEFINE the surface
  // along the cut — each with depth and its along-cut gradient (world, per-metre). plot draws a tick.
  std::set<int> cutVerts;
  int hv = 0;
  for (double t = r0; t <= r1; t += step * 0.5)
  {
    const int f = locateFace(sc.mesh.dcel, mkq(t), hv);
    if (f < 0)
    {
      continue;
    }
    hv = f;
    const Triangle &tri = sc.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    cutVerts.insert(tri.a);
    cutVerts.insert(tri.b);
    cutVerts.insert(tri.c);
  }
  for (const int v : cutVerts)
  {
    const Point &vp = sc.mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const double tv = vary(vp);
    if (tv < r0 || tv > r1)
    {
      continue;
    }
    const double zv = sc.mesh.tin.depth[static_cast<std::size_t>(v)];
    const double g = sc.mesh.af.vgrad[static_cast<std::size_t>(v)][gc] * scale;
    std::printf("V %.1f %.3f %.4f\n", tv, zv, g);
  }

  if (haveIns)
  {
    const Point q = mkq(ins);
    const int f = locateFace(sc.mesh.dcel, q, 0);
    if (f >= 0)
    {
      const double truth = truthT(ins);
      const double naive = baryDepth(sc.mesh.tin, f, q);
      const double mls = geoWith(sc.mesh, wf, SurfaceMethod::MlsC0, f, q);
      const double tan = geoWith(sc.mesh, wf, SurfaceMethod::TangentBlend, f, q);
      const double ct = geoWith(sc.mesh, wf, SurfaceMethod::CloughTocher, f, q);
      const std::array<double, 2> br = cornerBracket(sc.mesh.tin, f);
      const std::array<double, 2> span = cloughTocherControlSpan(sc.mesh.tin, sc.mesh.af.vgrad, f);
      const bool inBracket = ct >= br[0] - 0.01 && ct <= br[1] + 0.01;
      std::printf("INS %.1f %.3f %.3f %.3f %.3f %.3f\n", ins, truth, naive, mls, tan, ct);
      std::fprintf(stderr, "insertion @axis=%c t=%.1f: truth=%.2f naive=%.2f mls=%.2f tan=%.2f ct=%.2f\n", axis, ins,
                   truth, naive, mls, tan, ct);
      std::fprintf(stderr, "  face corners [%.2f,%.2f]  CT control span [%.2f,%.2f]  ct-overshoot within bracket? %s\n",
                   br[0], br[1], span[0], span[1], inBracket ? "YES (bracket-tension blind to it)" : "NO (escapes)");
    }
  }
  return 0;
}
