#include "interpolate/greedy_split.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "predicates.h"

namespace leadline
{
namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kFlatEps = 1e-9; // gradient magnitude (m/m) treated as exactly flat

double deg(double rad) { return rad * 180.0 / kPi; }

struct Grad2
{
  double gx = 0.0;
  double gy = 0.0;
  double mag = 0.0;
};

struct EdgeKink
{
  double tau = 0.0;
  double tauU = 0.0;
  double phi = 0.0;
  double phiDeg = 0.0;
  double dz = 0.0;
  double dM = 0.0;
  int f1 = -1;
  int f2 = -1;
};

struct EnergyStats
{
  double total = 0.0;
  double totalU = 0.0;
  int edges = 0;
  int kinked = 0;
  int faces = 0;
  int flatFaces = 0;
  int slivers = 0;
  int microSlivers = 0;
  double meanTau = 0.0;
  double maxTau = 0.0;
  double p90Tau = 0.0;
};

// Mutable triangulation used only inside this module. The public input/output remains TinField;
// edge and face adjacency here are rebuilt locally after topology mutations in this first extraction.
struct Mesh
{
  explicit Mesh(const Quantizer &q) : quant(q) {}
  Quantizer quant;
  std::vector<Point> verts;
  std::vector<double> z;
  std::vector<Triangle> tris;
  std::vector<ConstraintSegment> constraints;
  std::vector<std::array<int, 3>> tE;
  std::vector<int> eU, eV;
  std::vector<int> eF1, eF2;
  std::vector<unsigned char> eCon;
  std::vector<unsigned char> eWall;
  std::vector<unsigned char> eActive;
  std::vector<std::vector<int>> vf;
  std::map<std::pair<int, int>, int> edgeOf;
  std::vector<unsigned char> fCrop;
  std::set<std::pair<int, int>> conSet;
  std::set<std::pair<int, int>> wallSet;
  int origCount = 0;
  std::vector<double> vLo, vHi;
  std::vector<double> vPrior;
  std::vector<double> vTether;
};

int edgeId(std::map<std::pair<int, int>, int> &edgeOf, Mesh &p, int u, int v, int face)
{
  const auto key = std::make_pair(std::min(u, v), std::max(u, v));
  const auto it = edgeOf.find(key);
  if (it != edgeOf.end())
  {
    p.eF2[static_cast<std::size_t>(it->second)] = face;
    return it->second;
  }
  const int id = static_cast<int>(p.eU.size());
  edgeOf.emplace(key, id);
  p.eU.push_back(u);
  p.eV.push_back(v);
  p.eF1.push_back(face);
  p.eF2.push_back(-1);
  p.eCon.push_back(0);
  p.eWall.push_back(0);
  p.eActive.push_back(1);
  return id;
}

void rebuildEdges(Mesh &p)
{
  p.eU.clear();
  p.eV.clear();
  p.eF1.clear();
  p.eF2.clear();
  p.eCon.clear();
  p.eWall.clear();
  p.eActive.clear();
  p.tE.clear();
  p.edgeOf.clear();
  p.fCrop.assign(p.tris.size(), 0);
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    const Triangle &t = p.tris[f];
    const int fid = static_cast<int>(f);
    const int e0 = edgeId(p.edgeOf, p, t.a, t.b, fid);
    const int e1 = edgeId(p.edgeOf, p, t.b, t.c, fid);
    const int e2 = edgeId(p.edgeOf, p, t.c, t.a, fid);
    p.tE.push_back({e0, e1, e2});
  }
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const auto key = std::make_pair(std::min(p.eU[e], p.eV[e]), std::max(p.eU[e], p.eV[e]));
    const bool wall = p.wallSet.count(key) > 0;
    p.eWall[e] = wall ? 1 : 0;
    p.eCon[e] = (wall || p.conSet.count(key) > 0) ? 1 : 0; // walls are constrained too -> excluded
    if (p.eF2[e] < 0)
    {
      p.fCrop[static_cast<std::size_t>(p.eF1[e])] = 1;
    }
  }
  p.vf.assign(p.verts.size(), {});
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    const Triangle &t = p.tris[f];
    const int fid = static_cast<int>(f);
    p.vf[static_cast<std::size_t>(t.a)].push_back(fid);
    p.vf[static_cast<std::size_t>(t.b)].push_back(fid);
    p.vf[static_cast<std::size_t>(t.c)].push_back(fid);
  }
}

double wxAt(const Mesh &p, int i) { return p.quant.toWorldX(p.verts[static_cast<std::size_t>(i)].x); }
double wyAt(const Mesh &p, int i) { return p.quant.toWorldY(p.verts[static_cast<std::size_t>(i)].y); }

Grad2 faceGrad3(const Mesh &p, int a, int b, int c)
{
  const double ax = wxAt(p, a), ay = wyAt(p, a);
  const double bx = wxAt(p, b), by = wyAt(p, b);
  const double cx = wxAt(p, c), cy = wyAt(p, c);
  const double ux = bx - ax, uy = by - ay, vx = cx - ax, vy = cy - ay;
  const double du = p.z[static_cast<std::size_t>(b)] - p.z[static_cast<std::size_t>(a)];
  const double dv = p.z[static_cast<std::size_t>(c)] - p.z[static_cast<std::size_t>(a)];
  const double det = ux * vy - uy * vx;
  if (det == 0.0)
  {
    return Grad2{};
  }
  const double gx = (du * vy - dv * uy) / det;
  const double gy = (ux * dv - vx * du) / det;
  return Grad2{gx, gy, std::hypot(gx, gy)};
}

Grad2 faceGrad(const Mesh &p, int f)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  return faceGrad3(p, t.a, t.b, t.c);
}

bool edgeFrozen(const Mesh &p, int e)
{
  if (p.eActive[static_cast<std::size_t>(e)] == 0)
  {
    return true;
  }
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  if (f2 < 0 || p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return true;
  }
  return p.fCrop[static_cast<std::size_t>(f1)] != 0 || p.fCrop[static_cast<std::size_t>(f2)] != 0;
}

EdgeKink edgeKink(const Mesh &p, int e, double /*eps*/)
{
  EdgeKink k;
  k.f1 = p.eF1[static_cast<std::size_t>(e)];
  k.f2 = p.eF2[static_cast<std::size_t>(e)];
  const int u = p.eU[static_cast<std::size_t>(e)];
  const int v = p.eV[static_cast<std::size_t>(e)];
  k.dz = std::fabs(p.z[static_cast<std::size_t>(u)] - p.z[static_cast<std::size_t>(v)]);
  k.dM = std::hypot(wxAt(p, u) - wxAt(p, v), wyAt(p, u) - wyAt(p, v));
  if (edgeFrozen(p, e) || k.dM <= 0.0)
  {
    return k;
  }
  const Grad2 g1 = faceGrad(p, k.f1);
  const Grad2 g2 = faceGrad(p, k.f2);
  if (g1.mag < kFlatEps || g2.mag < kFlatEps)
  {
    return k; // a flat side is smooth by definition; flat_faces is the standing eye
  }
  const double dot = g1.gx * g2.gx + g1.gy * g2.gy;
  const double cosT = std::clamp(dot / (g1.mag * g2.mag), -1.0, 1.0);
  k.phiDeg = deg(std::acos(cosT));
  // eps^2 bias removed: with the flat guard in place, exactly parallel gradients must give phi == 0.
  k.phi = 1.0 - dot / (g1.mag * g2.mag);
  k.tauU = k.dz * std::max(0.0, k.phi);
  k.tau = k.tauU / k.dM;
  return k;
}

double minAngleDeg(const Mesh &p, int f)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  const double ax = wxAt(p, t.a), ay = wyAt(p, t.a);
  const double bx = wxAt(p, t.b), by = wyAt(p, t.b);
  const double cx = wxAt(p, t.c), cy = wyAt(p, t.c);
  const double a = std::hypot(bx - cx, by - cy);
  const double b = std::hypot(ax - cx, ay - cy);
  const double c = std::hypot(ax - bx, ay - by);
  const auto ang = [a, b, c](double opp, double s1, double s2)
  {
    return (opp > 0.0 && s1 > 0.0 && s2 > 0.0)
               ? std::acos(std::clamp((s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2), -1.0, 1.0))
               : kPi;
  };
  double best = ang(a, b, c);
  best = std::min(best, ang(b, a, c));
  return deg(std::min(best, ang(c, a, b)));
}

// --- shared flip/energy machinery (quad candidates, exact-convexity checks, local quad energy) ---

EnergyStats energyStats(const Mesh &p, double eps);

// Min interior angle (deg) of the triangle (a,b,c) by vertex indices.
double minAngleDeg3(const Mesh &p, int a, int b, int c)
{
  const double ax = wxAt(p, a), ay = wyAt(p, a);
  const double bx = wxAt(p, b), by = wyAt(p, b);
  const double cx = wxAt(p, c), cy = wyAt(p, c);
  const double la = std::hypot(bx - cx, by - cy);
  const double lb = std::hypot(ax - cx, ay - cy);
  const double lc = std::hypot(ax - bx, ay - by);
  const auto ang = [a, b, c](double opp, double s1, double s2)
  {
    return (opp > 0.0 && s1 > 0.0 && s2 > 0.0)
               ? std::acos(std::clamp((s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2), -1.0, 1.0))
               : kPi;
  };
  double best = ang(la, lb, lc);
  best = std::min(best, ang(lb, la, lc));
  return deg(std::min(best, ang(lc, la, lb)));
}

// tau of edge (a,b) between two triangles given by their third corners (x, y); a negative corner
// (or a frozen/boundary/constrained pair) means the edge carries no tension in that configuration.
double tauPair(const Mesh &p, int a, int b, int x, int y, double /*eps*/, bool unnorm = false)
{
  if (x < 0 || y < 0)
  {
    return 0.0;
  }
  const double dz = std::fabs(p.z[static_cast<std::size_t>(a)] - p.z[static_cast<std::size_t>(b)]);
  const double dM = std::hypot(wxAt(p, a) - wxAt(p, b), wyAt(p, a) - wyAt(p, b));
  if (dM <= 0.0 || dz <= 0.0)
  {
    return 0.0;
  }
  const Grad2 g1 = faceGrad3(p, a, b, x);
  const Grad2 g2 = faceGrad3(p, b, a, y);
  if (g1.mag < kFlatEps || g2.mag < kFlatEps)
  {
    return 0.0;
  }
  const double dot = g1.gx * g2.gx + g1.gy * g2.gy;
  // Same phi as edgeKink (no eps^2 bias): a flip must be scored by the objective it optimises.
  const double phi = 1.0 - dot / (g1.mag * g2.mag);
  const double tau = dz * std::max(0.0, phi);
  return unnorm ? tau : tau / dM;
}

// Local flip candidate: edge uv shared by T1=(u,v,c1) and T2=(v,u,c2) (both CCW), quad c1,u,c2,v.
struct QuadCand
{
  bool ok = false;
  int u = 0, v = 0, c1 = 0, c2 = 0;
};

QuadCand quadOfEdge(const Mesh &p, int e)
{
  QuadCand q;
  if (p.eActive[static_cast<std::size_t>(e)] == 0)
  {
    return q;
  }
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  if (f2 < 0 || p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return q; // boundary or constrained diagonal: never flipped
  }
  if (p.fCrop[static_cast<std::size_t>(f1)] != 0 || p.fCrop[static_cast<std::size_t>(f2)] != 0)
  {
    return q; // the frozen crop zone keeps its triangulation
  }
  const auto third = [&p](int f, int a, int b)
  {
    const Triangle &t = p.tris[static_cast<std::size_t>(f)];
    for (int i = 0; i < 3; ++i)
    {
      const int x = (&t.a)[i];
      const int y = (&t.a)[(i + 1) % 3];
      if (x == a && y == b)
      {
        return (&t.a)[(i + 2) % 3];
      }
    }
    return -1;
  };
  const int eu = p.eU[static_cast<std::size_t>(e)];
  const int ev = p.eV[static_cast<std::size_t>(e)];
  q.c1 = third(f1, eu, ev);
  if (q.c1 >= 0)
  {
    q.u = eu;
    q.v = ev;
  }
  else
  {
    q.c1 = third(f1, ev, eu);
    q.u = ev;
    q.v = eu;
  }
  q.c2 = q.c1 >= 0 ? third(f2, q.v, q.u) : -1;
  q.ok = q.c1 >= 0 && q.c2 >= 0;
  return q;
}

// Face across quad edge (a,b) other than face f; -1 = boundary / constrained / frozen neighbour
// (the edge carries no tension in any configuration of the quad).
int otherFace(const Mesh &p, const std::map<std::pair<int, int>, int> &edgeOf, int a, int b, int f)
{
  const auto it = edgeOf.find({std::min(a, b), std::max(a, b)});
  if (it == edgeOf.end())
  {
    return -1;
  }
  const int e = it->second;
  if (p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return -1;
  }
  const int fa = p.eF1[static_cast<std::size_t>(e)];
  const int fb = p.eF2[static_cast<std::size_t>(e)];
  const int other = fa == f ? fb : fa;
  if (other < 0 || p.fCrop[static_cast<std::size_t>(other)] != 0)
  {
    return -1;
  }
  return other;
}

// Third corner of face f (index) besides a and b, or -1.
int thirdCornerOfFace(const Mesh &p, int f, int a, int b)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  for (int i = 0; i < 3; ++i)
  {
    const int c = (&t.a)[i];
    if (c != a && c != b)
    {
      return c;
    }
  }
  return -1;
}

// tau of a quad-outer edge (a,b): local quad face contributes third corner x, the untouched
// neighbour (or nothing — boundary/frozen/constrained) contributes its own third corner.
double outerTau(const Mesh &p, const std::map<std::pair<int, int>, int> &edgeOf, int a, int b, int x, int localFace,
                double eps, bool unnorm)
{
  const int nf = otherFace(p, edgeOf, a, b, localFace);
  const int ny = nf >= 0 ? thirdCornerOfFace(p, nf, a, b) : -1;
  return tauPair(p, a, b, x, ny, eps, unnorm);
}

// Local kink energy of the quad around edge uv (5 terms): the diagonal plus the 4 outer edges.
double quadEnergy(const Mesh &p, const QuadCand &q, const std::map<std::pair<int, int>, int> &edgeOf, int localFace,
                  bool flipped, double eps, bool unnorm = false)
{
  const int u = q.u, v = q.v, c1 = q.c1, c2 = q.c2;
  if (flipped) // new diagonal (c1,c2), new faces (c1,u,c2) and (c1,c2,v)
  {
    return tauPair(p, c1, c2, u, v, eps, unnorm) + outerTau(p, edgeOf, c1, u, c2, localFace, eps, unnorm) +
           outerTau(p, edgeOf, u, c2, c1, localFace, eps, unnorm) +
           outerTau(p, edgeOf, v, c1, c2, localFace, eps, unnorm) +
           outerTau(p, edgeOf, c2, v, c1, localFace, eps, unnorm);
  }
  return tauPair(p, u, v, c1, c2, eps, unnorm) + outerTau(p, edgeOf, v, c1, u, localFace, eps, unnorm) +
         outerTau(p, edgeOf, c1, u, v, localFace, eps, unnorm) + outerTau(p, edgeOf, u, c2, v, localFace, eps, unnorm) +
         outerTau(p, edgeOf, c2, v, u, localFace, eps, unnorm);
}

bool quadConvex(const Mesh &p, const QuadCand &q)
{
  // Boundary cycle of the quad is c1 -> u -> c2 -> v (T1=(u,v,c1), T2=(v,u,c2), both CCW);
  // strict convexity = all four cycle turns left (exact orient2d).
  const auto &V = p.verts;
  const auto o = [&V](int a, int b, int c)
  { return orient2d(V[static_cast<std::size_t>(a)], V[static_cast<std::size_t>(b)], V[static_cast<std::size_t>(c)]); };
  return o(q.c1, q.u, q.c2) > 0 && o(q.u, q.c2, q.v) > 0 && o(q.c2, q.v, q.c1) > 0 && o(q.v, q.c1, q.u) > 0;
}

EnergyStats energyStats(const Mesh &p, double eps)
{
  EnergyStats st;
  st.faces = static_cast<int>(p.tris.size());
  std::vector<double> taus;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    if (p.eActive[e] == 0)
    {
      continue;
    }
    const EdgeKink k = edgeKink(p, static_cast<int>(e), eps);
    if (edgeFrozen(p, static_cast<int>(e)))
    {
      continue;
    }
    ++st.edges;
    if (k.tau <= 0.0)
    {
      continue;
    }
    ++st.kinked;
    st.total += k.tau;
    st.totalU += k.tauU;
    st.maxTau = std::max(st.maxTau, k.tau);
    taus.push_back(k.tau);
  }
  if (!taus.empty())
  {
    std::sort(taus.begin(), taus.end());
    st.meanTau = st.total / static_cast<double>(taus.size());
    st.p90Tau = taus[static_cast<std::size_t>(0.9 * static_cast<double>(taus.size() - 1))];
  }
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    if (faceGrad(p, static_cast<int>(f)).mag < kFlatEps)
    {
      ++st.flatFaces;
    }
    const double amin = minAngleDeg(p, static_cast<int>(f));
    if (amin < 5.0)
    {
      ++st.slivers;
    }
    if (amin < 1.0)
    {
      ++st.microSlivers;
    }
  }
  return st;
}

// --- cycle 3: per-level crossed-edge kink eye ----------------------------------------------

// Every edge whose endpoint depths straddle level L is crossed by the L-isobath; its plan turn is
// theta(e). This is the DIRECT objective (no marching, no stitching): count/max/mean turns per
struct SolverParams
{
  int budget = 0;
  double mu = 0.0;
  double muRel = 0.0;
  double sigma = 0.0;
  double zFrac = 1.0;
};

struct SolverCtx
{
  SolverParams pr;
  double eps = 0.0;
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
};

struct SolverStats
{
  int kept = 0, rejected = 0, invalid = 0, attempts = 0;
  int zMoves = 0, flips = 0;
  double e0 = 0.0, e1 = 0.0;
  double seconds = 0.0;
};

using EdgeKey = std::pair<int, int>;

EdgeKey canonEdge(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

// Undo journal: only writes are recorded, so an attempt costs O(local ops) to roll back.
struct UndoLog
{
  std::size_t triCount = 0;
  std::size_t vertCount = 0;
  std::vector<std::pair<int, Triangle>> tris;
  struct VState
  {
    int v = 0;
    Point pos;
    double z = 0.0;
  };
  std::vector<VState> verts;
};

void removeFaceRef(Mesh &p, int v, int f)
{
  std::vector<int> &faces = p.vf[static_cast<std::size_t>(v)];
  const auto it = std::lower_bound(faces.begin(), faces.end(), f);
  if (it != faces.end() && *it == f)
  {
    faces.erase(it);
  }
}

void addFaceRef(Mesh &p, int v, int f)
{
  std::vector<int> &faces = p.vf[static_cast<std::size_t>(v)];
  const auto it = std::lower_bound(faces.begin(), faces.end(), f);
  if (it == faces.end() || *it != f)
  {
    faces.insert(it, f);
  }
}

void setTri(Mesh &p, UndoLog &u, int f, const Triangle &t)
{
  u.tris.emplace_back(f, p.tris[static_cast<std::size_t>(f)]);
  const Triangle old = p.tris[static_cast<std::size_t>(f)];
  removeFaceRef(p, old.a, f);
  removeFaceRef(p, old.b, f);
  removeFaceRef(p, old.c, f);
  p.tris[static_cast<std::size_t>(f)] = t;
  addFaceRef(p, t.a, f);
  addFaceRef(p, t.b, f);
  addFaceRef(p, t.c, f);
}

void setZ(Mesh &p, UndoLog &u, int v, double z)
{
  u.verts.push_back({v, p.verts[static_cast<std::size_t>(v)], p.z[static_cast<std::size_t>(v)]});
  p.z[static_cast<std::size_t>(v)] = z;
}

void undoMesh(Mesh &p, const UndoLog &u)
{
  if (std::getenv("LL_GS_CHECK") != nullptr)
  {
    std::fprintf(stderr, "UNDO triCount=%zu vertCount=%zu writes=%zu:", u.triCount, u.vertCount, u.tris.size());
    for (const auto &kv : u.tris)
    {
      std::fprintf(stderr, " %d", kv.first);
    }
    std::fprintf(stderr, "\n");
  }
  p.tris.resize(u.triCount);
  // Reverse replay: the same face can be written more than once; only the oldest value is right.
  for (auto it = u.tris.rbegin(); it != u.tris.rend(); ++it)
  {
    if (it->first < static_cast<int>(p.tris.size()))
    {
      p.tris[static_cast<std::size_t>(it->first)] = it->second;
    }
  }
  for (auto it = u.verts.rbegin(); it != u.verts.rend(); ++it)
  {
    if (it->v < static_cast<int>(u.vertCount))
    {
      p.verts[static_cast<std::size_t>(it->v)] = it->pos;
      p.z[static_cast<std::size_t>(it->v)] = it->z;
    }
  }
  p.verts.resize(u.vertCount);
  p.z.resize(u.vertCount);
  p.vLo.resize(u.vertCount);
  p.vHi.resize(u.vertCount);
  p.vPrior.resize(u.vertCount);
  p.vTether.resize(u.vertCount);
  rebuildEdges(p);
}

// Diagnostic eye (LL_GS_CHECK=1): count non-CCW faces and name the operation that broke them.
int countInverted(const Mesh &p)
{
  int n = 0;
  for (const Triangle &t : p.tris)
  {
    if (orient2d(p.verts[static_cast<std::size_t>(t.a)], p.verts[static_cast<std::size_t>(t.b)],
                 p.verts[static_cast<std::size_t>(t.c)]) <= 0)
    {
      ++n;
    }
  }
  return n;
}

void debugCheck(const Mesh &p, const char *tag)
{
  if (std::getenv("LL_GS_CHECK") == nullptr)
  {
    return;
  }
  const int n = countInverted(p);
  if (n > 0)
  {
    for (std::size_t f = 0; f < p.tris.size(); ++f)
    {
      const Triangle &t = p.tris[f];
      const Point &A = p.verts[static_cast<std::size_t>(t.a)];
      const Point &B = p.verts[static_cast<std::size_t>(t.b)];
      const Point &C = p.verts[static_cast<std::size_t>(t.c)];
      if (orient2d(A, B, C) <= 0)
      {
        std::fprintf(stderr, "INV %s n=%d tris=%zu f=%zu tri=(%d:%lld,%lld|%d:%lld,%lld|%d:%lld,%lld)\n", tag, n,
                     p.tris.size(), f, t.a, static_cast<long long>(A.x), static_cast<long long>(A.y), t.b,
                     static_cast<long long>(B.x), static_cast<long long>(B.y), t.c, static_cast<long long>(C.x),
                     static_cast<long long>(C.y));
        break;
      }
    }
  }
}

double sumPairsU(const Mesh &p, const std::map<EdgeKey, int> &edgeOf, const std::set<EdgeKey> &keys, double eps)
{
  double s = 0.0;
  for (const EdgeKey &k : keys)
  {
    const auto it = edgeOf.find(k);
    if (it == edgeOf.end())
    {
      continue;
    }
    s += edgeKink(p, it->second, eps).tauU;
  }
  return s;
}

std::set<EdgeKey> pairsOfFaces(const Mesh &p, std::initializer_list<int> faces)
{
  std::set<EdgeKey> keys;
  for (const int f : faces)
  {
    const Triangle &t = p.tris[static_cast<std::size_t>(f)];
    keys.insert(canonEdge(t.a, t.b));
    keys.insert(canonEdge(t.b, t.c));
    keys.insert(canonEdge(t.c, t.a));
  }
  return keys;
}

// A queue node ordered by score (descending) then canonical vertex pair (deterministic ties).
struct TauNode
{
  double score = 0.0;
  EdgeKey key;
};

struct TauNodeLess
{
  bool operator()(const TauNode &a, const TauNode &b) const
  {
    if (a.score != b.score)
    {
      return a.score > b.score;
    }
    return a.key < b.key;
  }
};

class TauQueue
{
public:
  void set(const EdgeKey &k, double score)
  {
    const auto it = cur_.find(k);
    if (it != cur_.end())
    {
      if (it->second == score)
      {
        return;
      }
      nodes_.erase(TauNode{it->second, k});
      cur_.erase(it);
    }
    if (score > 0.0)
    {
      cur_.emplace(k, score);
      nodes_.insert(TauNode{score, k});
    }
  }
  [[nodiscard]] bool top(TauNode *out) const
  {
    if (nodes_.empty())
    {
      return false;
    }
    *out = *nodes_.begin();
    return true;
  }
  void pop(const EdgeKey &k) { set(k, 0.0); }
  [[nodiscard]] std::size_t size() const { return nodes_.size(); }

private:
  std::set<TauNode, TauNodeLess> nodes_;
  std::map<EdgeKey, double> cur_;
};

// The queue score of a free edge: its unnormalised kink energy tau = |dz| * phi (the selected
// objective; the len/sliver order ablations were purged).
double keyScore(const Mesh &p, const EdgeKey &k, const std::map<EdgeKey, int> &edgeOf, double eps)
{
  const auto it = edgeOf.find(k);
  if (it == edgeOf.end() || edgeFrozen(p, it->second))
  {
    return 0.0;
  }
  return edgeKink(p, it->second, eps).tauU;
}

void resetQueue(TauQueue &q, const Mesh &p, double eps)
{
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const int eid = static_cast<int>(e);
    if (p.eActive[e] == 0 || edgeFrozen(p, eid))
    {
      continue;
    }
    const double s = edgeKink(p, eid, eps).tauU;
    if (s > 0.0)
    {
      q.set(canonEdge(p.eU[e], p.eV[e]), s);
    }
  }
}

void replaceFaceIncidence(Mesh &p, int e, int oldFace, int newFace);
int appendFreeEdge(Mesh &p, int u, int v, int f1, int f2);
void deactivateEdge(Mesh &p, int e);
bool edgeIdAt(const Mesh &p, int a, int b, int *out);

void appendTri(Mesh &p, const Triangle &t)
{
  const int f = static_cast<int>(p.tris.size());
  p.tris.push_back(t);
  p.fCrop.push_back(0);
  addFaceRef(p, t.a, f);
  addFaceRef(p, t.b, f);
  addFaceRef(p, t.c, f);
}

// Split the free edge at a snapped midpoint. Atomic: every orientation is validated on the integer
// grid before any write. Returns the new vertex or -1. `structGain` is the exact EU drop of the
// topology change alone (before relaxation).
struct SplitOut
{
  int w = -1;
  int a = -1, b = -1, c1 = -1, c2 = -1;
  double structGain = 0.0;
};

SplitOut splitFreeEdge(Mesh &p, const EdgeKey &key, const SolverCtx &ctx, const std::map<EdgeKey, int> &edgeOf,
                       UndoLog &u)
{
  SplitOut out;
  const auto it = edgeOf.find(key);
  if (it == edgeOf.end() || edgeFrozen(p, it->second))
  {
    return out;
  }
  const int e = it->second;
  const QuadCand q = quadOfEdge(p, e);
  if (!q.ok || !quadConvex(p, q))
  {
    return out;
  }
  const int a = q.u, b = q.v, c1 = q.c1, c2 = q.c2;
  const double mx = 0.5 * (wxAt(p, a) + wxAt(p, b));
  const double my = 0.5 * (wyAt(p, a) + wyAt(p, b));
  Point w = p.quant.toGrid(mx, my);
  const auto &V = p.verts;
  const Point &va = V[static_cast<std::size_t>(a)];
  const Point &vb = V[static_cast<std::size_t>(b)];
  const Point &vc1 = V[static_cast<std::size_t>(c1)];
  const Point &vc2 = V[static_cast<std::size_t>(c2)];
  const auto okQuad = [&](const Point &q)
  {
    return orient2d(va, q, vc1) > 0 && orient2d(q, vb, vc1) > 0 && orient2d(vb, q, vc2) > 0 && orient2d(q, va, vc2) > 0;
  };
  if ((w.x == va.x && w.y == va.y) || (w.x == vb.x && w.y == vb.y))
  {
    return out;
  }
  if (ctx.taken.count({w.x, w.y}) > 0 || !okQuad(w))
  {
    return out;
  }
  if (std::getenv("LL_GS_CHECK") != nullptr)
  {
    std::fprintf(stderr, "SPLIT a=%d b=%d c1=%d c2=%d w=(%lld,%lld) f1=%d f2=%d o=%lld,%lld,%lld,%lld\n", a, b, c1, c2,
                 static_cast<long long>(w.x), static_cast<long long>(w.y), p.eF1[static_cast<std::size_t>(e)],
                 p.eF2[static_cast<std::size_t>(e)], static_cast<long long>(orient2d(va, w, vc1)),
                 static_cast<long long>(orient2d(w, vb, vc1)), static_cast<long long>(orient2d(vb, w, vc2)),
                 static_cast<long long>(orient2d(w, va, vc2)));
  }
  const double lo = std::min(p.z[static_cast<std::size_t>(a)], p.z[static_cast<std::size_t>(b)]);
  const double hi = std::max(p.z[static_cast<std::size_t>(a)], p.z[static_cast<std::size_t>(b)]);
  if (!(hi > lo))
  {
    return out;
  }
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  int eC1U = -1, eVC1 = -1, eC2V = -1, eUC2 = -1;
  if (!edgeIdAt(p, c1, a, &eC1U) || !edgeIdAt(p, b, c1, &eVC1) || !edgeIdAt(p, c2, b, &eC2V) ||
      !edgeIdAt(p, a, c2, &eUC2))
  {
    return out;
  }
  const std::set<EdgeKey> before = pairsOfFaces(p, {f1, f2});
  const double beforeSum = sumPairsU(p, edgeOf, before, ctx.eps);
  const int nv = static_cast<int>(p.verts.size());
  const int f3 = static_cast<int>(p.tris.size());
  u.triCount = p.tris.size();
  u.vertCount = p.verts.size();
  p.verts.push_back(w);
  p.z.push_back(0.5 * (p.z[static_cast<std::size_t>(a)] + p.z[static_cast<std::size_t>(b)]));
  p.vLo.push_back(lo);
  p.vHi.push_back(hi);
  p.vPrior.push_back(p.z.back());
  const double relW = ctx.pr.sigma > 0.0 ? 1.0 / (ctx.pr.sigma * (hi - lo)) / (ctx.pr.sigma * (hi - lo)) : 0.0;
  p.vTether.push_back(relW);
  p.vf.push_back({});
  setTri(p, u, f1, Triangle{a, nv, c1});
  setTri(p, u, f2, Triangle{nv, b, c1});
  appendTri(p, Triangle{b, nv, c2});
  appendTri(p, Triangle{nv, a, c2});
  replaceFaceIncidence(p, eVC1, f1, f2);
  replaceFaceIncidence(p, eC2V, f2, f3);
  replaceFaceIncidence(p, eUC2, f2, f3 + 1);
  deactivateEdge(p, e);
  const int eUW = appendFreeEdge(p, a, nv, f1, f3 + 1);
  const int eWC1 = appendFreeEdge(p, nv, c1, f1, f2);
  const int eWV = appendFreeEdge(p, nv, b, f2, f3);
  const int eWC2 = appendFreeEdge(p, nv, c2, f3, f3 + 1);
  p.tE[static_cast<std::size_t>(f1)] = {eUW, eWC1, eC1U};
  p.tE[static_cast<std::size_t>(f2)] = {eWV, eVC1, eWC1};
  p.tE.push_back({eWV, eWC2, eC2V});
  p.tE.push_back({eUW, eUC2, eWC2});
  debugCheck(p, "split");
  if (std::getenv("LL_GS_CHECK") != nullptr && countInverted(p) > 0)
  {
    const Triangle t1 = p.tris[static_cast<std::size_t>(f1)];
    const Triangle t2 = p.tris[static_cast<std::size_t>(f2)];
    const Triangle t3 = p.tris[static_cast<std::size_t>(f3)];
    const Triangle t4 = p.tris[static_cast<std::size_t>(f3 + 1)];
    std::fprintf(stderr, "  WROTE f1=%d(%d,%d,%d) f2=%d(%d,%d,%d) f3=%d(%d,%d,%d) f4=%d(%d,%d,%d)\n", f1, t1.a, t1.b,
                 t1.c, f2, t2.a, t2.b, t2.c, f3, t3.a, t3.b, t3.c, f3 + 1, t4.a, t4.b, t4.c);
  }
  const std::map<EdgeKey, int> &afterEdgeOf = p.edgeOf;
  const std::set<EdgeKey> after = pairsOfFaces(p, {f1, f2, f3, f3 + 1});
  out.structGain = beforeSum - sumPairsU(p, afterEdgeOf, after, ctx.eps);
  out.w = nv;
  out.a = a;
  out.b = b;
  out.c1 = c1;
  out.c2 = c2;
  return out;
}

// Local EU of vertex v over the distinct edges of its incident faces (+ optional tether to prior).
double vertexEnergyU(const Mesh &p, const std::vector<std::vector<int>> &vf, const std::map<EdgeKey, int> &edgeOf,
                     int v, double eps)
{
  std::set<EdgeKey> keys;
  for (const int f : vf[static_cast<std::size_t>(v)])
  {
    for (const int e : p.tE[static_cast<std::size_t>(f)])
    {
      keys.insert(canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]));
    }
  }
  double s = sumPairsU(p, edgeOf, keys, eps);
  const double tether = p.vTether[static_cast<std::size_t>(v)];
  if (tether > 0.0)
  {
    const double d = p.z[static_cast<std::size_t>(v)] - p.vPrior[static_cast<std::size_t>(v)];
    s += tether * d * d;
  }
  return s;
}

// One strict euclidean/ladder-bracket z descent probe for free vertex v. Returns the EU drop.
double descendZOne(Mesh &p, const std::vector<std::vector<int>> &vf, const std::map<EdgeKey, int> &edgeOf, int v,
                   double eps, double zFrac, UndoLog &u)
{
  const double lo = p.vLo[static_cast<std::size_t>(v)];
  const double hi = p.vHi[static_cast<std::size_t>(v)];
  if (!(hi > lo))
  {
    return 0.0;
  }
  const double z0 = p.z[static_cast<std::size_t>(v)];
  const double prior = p.vPrior[static_cast<std::size_t>(v)];
  const double lim = zFrac * (hi - lo);
  const double e0 = vertexEnergyU(p, vf, edgeOf, v, eps);
  double bestZ = z0;
  double bestE = e0;
  for (const double frac : {0.5, 0.25, 0.1, 0.03, 0.01})
  {
    const double step = frac * (hi - lo);
    for (const double cand : {z0 - step, z0 + step})
    {
      if (cand <= lo || cand >= hi || cand == z0 || std::fabs(cand - prior) > lim + 1e-12)
      {
        continue;
      }
      p.z[static_cast<std::size_t>(v)] = cand;
      const double e = vertexEnergyU(p, vf, edgeOf, v, eps);
      if (e < bestE - 1e-15)
      {
        bestE = e;
        bestZ = cand;
      }
    }
  }
  p.z[static_cast<std::size_t>(v)] = z0;
  if (bestZ == z0)
  {
    return 0.0;
  }
  setZ(p, u, v, bestZ);
  return e0 - bestE;
}

void replaceFaceIncidence(Mesh &p, int e, int oldFace, int newFace)
{
  if (p.eF1[static_cast<std::size_t>(e)] == oldFace)
  {
    p.eF1[static_cast<std::size_t>(e)] = newFace;
    return;
  }
  if (p.eF2[static_cast<std::size_t>(e)] == oldFace)
  {
    p.eF2[static_cast<std::size_t>(e)] = newFace;
  }
}

int appendFreeEdge(Mesh &p, int u, int v, int f1, int f2)
{
  const int id = static_cast<int>(p.eU.size());
  p.eU.push_back(u);
  p.eV.push_back(v);
  p.eF1.push_back(f1);
  p.eF2.push_back(f2);
  p.eCon.push_back(0);
  p.eWall.push_back(0);
  p.eActive.push_back(1);
  p.edgeOf.emplace(canonEdge(u, v), id);
  return id;
}

void deactivateEdge(Mesh &p, int e)
{
  p.edgeOf.erase(canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]));
  p.eActive[static_cast<std::size_t>(e)] = 0;
  p.eF1[static_cast<std::size_t>(e)] = -1;
  p.eF2[static_cast<std::size_t>(e)] = -1;
}

bool edgeIdAt(const Mesh &p, int a, int b, int *out)
{
  const auto it = p.edgeOf.find(canonEdge(a, b));
  if (it == p.edgeOf.end())
  {
    return false;
  }
  *out = it->second;
  return true;
}

bool flipTopology(Mesh &p, UndoLog &u, int e, const QuadCand &q, int f1, int f2)
{
  int eC1U = -1, eUC2 = -1, eC2V = -1, eVC1 = -1;
  if (!edgeIdAt(p, q.c1, q.u, &eC1U) || !edgeIdAt(p, q.u, q.c2, &eUC2) || !edgeIdAt(p, q.c2, q.v, &eC2V) ||
      !edgeIdAt(p, q.v, q.c1, &eVC1))
  {
    return false;
  }
  setTri(p, u, f1, Triangle{q.c1, q.u, q.c2});
  setTri(p, u, f2, Triangle{q.c1, q.c2, q.v});
  replaceFaceIncidence(p, eVC1, f1, f2);
  replaceFaceIncidence(p, eUC2, f2, f1);
  deactivateEdge(p, e);
  const int eC1C2 = appendFreeEdge(p, q.c2, q.c1, f1, f2);
  p.tE[static_cast<std::size_t>(f1)] = {eC1U, eUC2, eC1C2};
  p.tE[static_cast<std::size_t>(f2)] = {eC1C2, eC2V, eVC1};
  return true;
}

// Local flip pass seeded by the affected faces. Every accepted flip's global EU change equals its
// 5-edge quad change exactly; the same 20-degree Rippa guard as the global path is applied.
int localFlipPass(Mesh &p, const std::vector<int> &seeds, double eps, double minGain, bool sliverOnly, int maxFlips,
                  UndoLog &u, double *delta, std::set<EdgeKey> &tracked)
{
  int flips = 0;
  bool again = true;
  while (again && flips < maxFlips)
  {
    again = false;
    std::set<int> cands;
    for (const int s : seeds)
    {
      for (const int f : p.vf[static_cast<std::size_t>(s)])
      {
        for (const int e : p.tE[static_cast<std::size_t>(f)])
        {
          if (p.eActive[static_cast<std::size_t>(e)] != 0)
          {
            cands.insert(e);
          }
        }
      }
    }
    for (const int e : cands)
    {
      const QuadCand q = quadOfEdge(p, e);
      if (!q.ok || !quadConvex(p, q))
      {
        continue;
      }
      const int f1 = p.eF1[static_cast<std::size_t>(e)];
      const int f2 = p.eF2[static_cast<std::size_t>(e)];
      const double oldE = quadEnergy(p, q, p.edgeOf, f1, false, eps, true);
      const double newE = quadEnergy(p, q, p.edgeOf, f1, true, eps, true);
      if (oldE - newE <= minGain)
      {
        continue;
      }
      const double oldMin = std::min(minAngleDeg(p, f1), minAngleDeg(p, f2));
      const double newMin = std::min(minAngleDeg3(p, q.c1, q.u, q.c2), minAngleDeg3(p, q.c1, q.c2, q.v));
      if (sliverOnly && !(oldMin < 20.0 && newMin > oldMin + 1e-9))
      {
        continue;
      }
      if (newMin < 20.0 && newMin < oldMin)
      {
        continue;
      }
      if (!flipTopology(p, u, e, q, f1, f2))
      {
        continue;
      }
      tracked.insert(canonEdge(q.u, q.v));
      *delta += oldE - newE;
      ++flips;
      again = true;
      debugCheck(p, "flip");
      break;
    }
  }
  return flips;
}

void collectRegionKeys(const Mesh &p, const std::vector<std::vector<int>> &vf, const std::vector<int> &seeds,
                       std::set<EdgeKey> &out)
{
  for (const int s : seeds)
  {
    for (const int f : vf[static_cast<std::size_t>(s)])
    {
      for (const int e : p.tE[static_cast<std::size_t>(f)])
      {
        out.insert(canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]));
      }
    }
  }
}

// Immediate local relaxation around the inserted vertex: z descent then sliver-repair flips, two
// sweeps (the selected winner: always z, always sliver-repair flips, no xy, no energy-driven flips).
double relaxNeighborhood(Mesh &p, const std::vector<int> &seeds, const SolverCtx &ctx, UndoLog &u, SolverStats &st,
                         std::set<EdgeKey> &tracked)
{
  double gain = 0.0;
  for (int sweep = 0; sweep < 2; ++sweep)
  {
    bool changed = false;
    const std::vector<std::vector<int>> &vf = p.vf;
    const std::map<EdgeKey, int> &edgeOf = p.edgeOf;
    for (const int v : seeds)
    {
      if (v < p.origCount)
      {
        continue;
      }
      const double d = descendZOne(p, vf, edgeOf, v, ctx.eps, ctx.pr.zFrac, u);
      if (d != 0.0)
      {
        gain += d;
        ++st.zMoves;
        changed = true;
        debugCheck(p, "z");
      }
    }
    double fd = 0.0;
    const int n = localFlipPass(p, seeds, ctx.eps, 0.0, true, 24, u, &fd, tracked);
    if (n > 0)
    {
      gain += fd;
      st.flips += n;
      changed = true;
    }
    if (!changed)
    {
      break;
    }
  }
  return gain;
}

struct Attempt
{
  bool placed = false;
  double gain = 0.0;
  std::vector<int> seeds;
};

Attempt attemptGreedySplit(Mesh &p, const EdgeKey &key, SolverCtx &ctx, const std::map<EdgeKey, int> &edgeOf,
                           UndoLog &u, SolverStats &st, std::set<EdgeKey> &tracked)
{
  Attempt att;
  const SplitOut so = splitFreeEdge(p, key, ctx, edgeOf, u);
  if (so.w < 0)
  {
    return att;
  }
  att.placed = true;
  att.gain = so.structGain;
  att.seeds = {so.w, so.a, so.b, so.c1, so.c2};
  std::sort(att.seeds.begin(), att.seeds.end());
  att.gain += relaxNeighborhood(p, att.seeds, ctx, u, st, tracked);
  return att;
}

void refreshQueue(TauQueue &q, const Mesh &p, const SolverCtx &ctx, const std::set<EdgeKey> &tracked,
                  const std::vector<int> &seeds)
{
  std::set<EdgeKey> keys = tracked;
  const std::vector<std::vector<int>> &vf = p.vf;
  collectRegionKeys(p, vf, seeds, keys);
  const std::map<EdgeKey, int> &edgeOf = p.edgeOf;
  for (const EdgeKey &k : keys)
  {
    q.set(k, keyScore(p, k, edgeOf, ctx.eps));
  }
}

SolverStats runGreedySplit(Mesh &p, SolverCtx &ctx)
{
  SolverStats st;
  const auto t0 = std::chrono::steady_clock::now();
  const EnergyStats est0 = energyStats(p, ctx.eps);
  st.e0 = est0.totalU;
  const double muEff = ctx.pr.mu + ctx.pr.muRel * st.e0 / static_cast<double>(std::max(1, est0.edges));
  TauQueue q;
  resetQueue(q, p, ctx.eps);
  std::set<EdgeKey> banned;
  while (st.kept < ctx.pr.budget)
  {
    TauNode top;
    if (!q.top(&top) || top.score <= muEff)
    {
      break;
    }
    const EdgeKey key = top.key;
    q.pop(key);
    if (banned.count(key) > 0)
    {
      continue;
    }
    ++st.attempts;
    UndoLog u;
    u.triCount = p.tris.size();
    u.vertCount = p.verts.size();
    std::map<EdgeKey, int> edgeOf = p.edgeOf;
    std::set<EdgeKey> tracked;
    const Attempt att = attemptGreedySplit(p, key, ctx, edgeOf, u, st, tracked);
    if (!att.placed)
    {
      ++st.invalid;
      banned.insert(key);
      continue;
    }
    if (att.gain > muEff)
    {
      // The inserted vertex is the largest index in the sorted seed list.
      const int wv = *std::max_element(att.seeds.begin(), att.seeds.end());
      ctx.taken.insert({p.verts[static_cast<std::size_t>(wv)].x, p.verts[static_cast<std::size_t>(wv)].y});
      ++st.kept;
      refreshQueue(q, p, ctx, tracked, att.seeds);
    }
    else
    {
      undoMesh(p, u);
      ++st.rejected;
      banned.insert(key);
    }
  }
  st.e1 = energyStats(p, ctx.eps).totalU;
  st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  return st;
}

Mesh makeMesh(const TinField &tin, const Quantizer &quant, const std::vector<unsigned char> &frozenFaces)
{
  Mesh p(quant);
  p.verts = tin.ct.mesh.vertices;
  p.z = tin.depth;
  p.tris = tin.ct.mesh.triangles;
  p.constraints = tin.ct.constrained;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    const auto key = std::make_pair(std::min(c.u, c.v), std::max(c.u, c.v));
    (c.wall ? p.wallSet : p.conSet).insert(key);
  }
  p.origCount = static_cast<int>(p.verts.size());
  p.vPrior = p.z;
  p.vLo = p.z;
  p.vHi = p.z;
  p.vTether.assign(p.z.size(), 0.0);
  rebuildEdges(p);
  if (!frozenFaces.empty())
  {
    for (std::size_t f = 0; f < p.tris.size() && f < frozenFaces.size(); ++f)
    {
      p.fCrop[f] = (p.fCrop[f] != 0 || frozenFaces[f] != 0) ? 1 : 0;
    }
  }
  return p;
}

int countBracketViolations(const Mesh &p)
{
  int n = 0;
  for (int v = p.origCount; v < static_cast<int>(p.verts.size()); ++v)
  {
    const double z = p.z[static_cast<std::size_t>(v)];
    if (z < p.vLo[static_cast<std::size_t>(v)] - 1e-9 || z > p.vHi[static_cast<std::size_t>(v)] + 1e-9)
    {
      ++n;
    }
  }
  return n;
}

int countMovedOriginals(const Mesh &p)
{
  int n = 0;
  for (int v = 0; v < p.origCount; ++v)
  {
    if (p.z[static_cast<std::size_t>(v)] != p.vPrior[static_cast<std::size_t>(v)])
    {
      ++n;
    }
  }
  return n;
}

bool faceHasVertex(const Triangle &t, int v) { return t.a == v || t.b == v || t.c == v; }

bool edgeHasFace(const Mesh &p, int e, int f)
{
  return p.eF1[static_cast<std::size_t>(e)] == f || p.eF2[static_cast<std::size_t>(e)] == f;
}

int countTopologyViolations(const Mesh &p)
{
  int bad = 0;
  for (std::size_t fi = 0; fi < p.tris.size(); ++fi)
  {
    const int f = static_cast<int>(fi);
    const Triangle &t = p.tris[fi];
    const int corners[3] = {t.a, t.b, t.c};
    for (const int v : corners)
    {
      const auto &faces = p.vf[static_cast<std::size_t>(v)];
      if (!std::binary_search(faces.begin(), faces.end(), f))
      {
        ++bad;
      }
    }
    const int endp[3][2] = {{t.a, t.b}, {t.b, t.c}, {t.c, t.a}};
    for (int side = 0; side < 3; ++side)
    {
      const int e = p.tE[fi][static_cast<std::size_t>(side)];
      if (e < 0 || static_cast<std::size_t>(e) >= p.eU.size() || p.eActive[static_cast<std::size_t>(e)] == 0 ||
          canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]) !=
              canonEdge(endp[side][0], endp[side][1]) ||
          !edgeHasFace(p, e, f))
      {
        ++bad;
      }
    }
  }
  for (std::size_t ei = 0; ei < p.eU.size(); ++ei)
  {
    if (p.eActive[ei] == 0)
    {
      continue;
    }
    const int e = static_cast<int>(ei);
    const auto key = canonEdge(p.eU[ei], p.eV[ei]);
    const auto it = p.edgeOf.find(key);
    if (it == p.edgeOf.end() || it->second != e)
    {
      ++bad;
    }
    const int u = p.eU[ei];
    const int v = p.eV[ei];
    const int f1 = p.eF1[ei];
    const int f2 = p.eF2[ei];
    if (f1 < 0 || static_cast<std::size_t>(f1) >= p.tris.size() ||
        !faceHasVertex(p.tris[static_cast<std::size_t>(f1)], u) ||
        !faceHasVertex(p.tris[static_cast<std::size_t>(f1)], v))
    {
      ++bad;
    }
    if (f2 >= 0 &&
        (static_cast<std::size_t>(f2) >= p.tris.size() || !faceHasVertex(p.tris[static_cast<std::size_t>(f2)], u) ||
         !faceHasVertex(p.tris[static_cast<std::size_t>(f2)], v)))
    {
      ++bad;
    }
  }
  return bad;
}

TinField meshTin(const Mesh &p)
{
  return buildTinField(ConstrainedTriangulation{Triangulation{p.verts, p.tris}, p.constraints}, p.z);
}

} // namespace

double greedySplitEnergy(const TinField &tin, const Quantizer &quant)
{
  const Mesh p = makeMesh(tin, quant, {});
  return energyStats(p, 1e-6).totalU;
}

GreedySplitResult greedySplitDensify(const TinField &tin, const CdtInput &in, const Quantizer &quant,
                                     const GreedySplitParams &params, const std::vector<unsigned char> &frozenFaces)
{
  GreedySplitResult res;
  res.input = in;
  res.originalNodeCount = static_cast<int>(in.nodes.size());
  Mesh mesh = makeMesh(tin, quant, frozenFaces);
  mesh.origCount = res.originalNodeCount;
  SolverCtx ctx;
  ctx.pr.budget = params.insertionBudget;
  ctx.pr.mu = params.pointCost;
  ctx.pr.muRel = params.relativePointCost;
  ctx.pr.sigma = params.priorSigma;
  ctx.pr.zFrac = params.maxPriorShiftFraction;
  ctx.eps = 1e-6;
  for (const Point &v : mesh.verts)
  {
    ctx.taken.insert({v.x, v.y});
  }
  const SolverStats st = runGreedySplit(mesh, ctx);
  res.stats.kept = st.kept;
  res.stats.rejected = st.rejected;
  res.stats.invalid = st.invalid;
  res.stats.attempts = st.attempts;
  res.stats.zMoves = st.zMoves;
  res.stats.flips = st.flips;
  res.stats.energyBefore = st.e0;
  res.stats.energyAfter = st.e1;
  res.stats.seconds = st.seconds;
  res.stats.bracketViolations = countBracketViolations(mesh);
  res.stats.originalsMoved = countMovedOriginals(mesh);
  res.stats.invertedTriangles = countInverted(mesh);
  res.stats.topologyViolations = countTopologyViolations(mesh);
  for (int v = res.originalNodeCount; v < static_cast<int>(mesh.verts.size()); ++v)
  {
    res.input.nodes.push_back(mesh.verts[static_cast<std::size_t>(v)]);
    res.input.depth.push_back(mesh.z[static_cast<std::size_t>(v)]);
    res.input.wallNode.push_back(false);
  }
  res.tin = meshTin(mesh);
  return res;
}

} // namespace leadline
