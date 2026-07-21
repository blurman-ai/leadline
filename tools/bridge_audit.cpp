// BRIDGE_AUDIT (#139 rung L0): characterize the TIN's BRIDGE FACES — triangles whose corner-depth
// span escapes the chart-interval strip of their own P1 depth (validate/point_probe.h's
// faceEscapesStrip). #131 localized the largest remaining field error to the flat/channel
// categories, where no z-rule can help because the face corners never sample the dredged bed; this
// tool measures that topology claim directly: how many such faces exist, in which category, how
// wide they span, whether any corner touches the bed at all, and how much of the field's naive
// error they own. It also enumerates the entrance strip node by node — an EMPTY bed row there is
// the finding #139 §1 left open. NUMBERS ONLY: the agent forms the verdict (canon #100).
// v2-only (the analytic categorizer and the held-out truth are the scene's); a real-chart mode
// belongs to rung L4. Logic C++, deterministic; no plot.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "geomorph/flat_correct.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "point.h"
#include "seabed_verif.h"
#include "tin_field.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"
#include "validate/scoreboard.h"

using namespace leadline;

namespace
{

struct Args
{
  int stride = 1;
  double stripY1 = 120.0; // entrance strip runs from the shoreline to the first axis sounding
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  if (argc > 2)
  {
    a.stride = std::max(1, std::atoi(argv[2]));
  }
  if (argc > 3)
  {
    a.stripY1 = std::atof(argv[3]);
  }
  return a;
}

// One face's audit record; cat/cx/cy come from the centroid, as faceCategories does.
struct FaceRec
{
  bool bridge = false;
  bool flat = false; // isFlatFace: three EQUAL corner depths — a same-rung pocket face
  bool bedCorner = false;
  GeoCat cat = GeoCat::Slope;
  double lo = 0.0, hi = 0.0;
  double cx = 0.0, cy = 0.0;
};

// A corner that samples the dredged bed: its analytic category IS the horizontal bed (Flat =
// off-axis bed, ThalwegAxis = the axis band). A bridge face with no such corner is the defect —
// its three corners know nothing of the cut, so every z-rule evaluated on it reads the rim.
bool faceHasBedCorner(const Stage4Mesh &mesh, int face, const NodeCategorizer &cat)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  for (const int v : {t.a, t.b, t.c})
  {
    const Point &p = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const GeoCat c = cat(mesh.quant.toWorldX(p.x), mesh.quant.toWorldY(p.y));
    if (c == GeoCat::Flat || c == GeoCat::ThalwegAxis)
    {
      return true;
    }
  }
  return false;
}

std::vector<FaceRec> auditFaces(const ProbeEnv &env, const NodeCategorizer &cat)
{
  const Stage4Mesh &mesh = env.mesh;
  std::vector<FaceRec> recs(mesh.tin.ct.mesh.triangles.size());
  for (std::size_t f = 0; f < recs.size(); ++f)
  {
    const int face = static_cast<int>(f);
    const Point c = faceCentroid(mesh.tin, face);
    const std::array<double, 3> d = faceDepths(mesh.tin, face);
    FaceRec &r = recs[f];
    r.cx = mesh.quant.toWorldX(c.x);
    r.cy = mesh.quant.toWorldY(c.y);
    r.cat = cat(r.cx, r.cy);
    r.lo = std::min({d[0], d[1], d[2]});
    r.hi = std::max({d[0], d[1], d[2]});
    r.bridge = faceEscapesStrip(env, face, baryDepth(mesh.tin, face, c));
    r.flat = isFlatFace(mesh.tin, face);
    r.bedCorner = faceHasBedCorner(mesh, face, cat);
  }
  return recs;
}

struct CatFaceStat
{
  int faces = 0;
  int bridges = 0;
  int flats = 0;
  int bridgesWithBed = 0;
  double spanSum = 0.0;
  double spanMax = 0.0;
};

std::array<CatFaceStat, kGeoCatCount> faceStats(const std::vector<FaceRec> &recs)
{
  std::array<CatFaceStat, kGeoCatCount> s{};
  for (const FaceRec &r : recs)
  {
    CatFaceStat &c = s[static_cast<std::size_t>(r.cat)];
    ++c.faces;
    c.flats += r.flat ? 1 : 0;
    if (r.bridge)
    {
      ++c.bridges;
      c.bridgesWithBed += r.bedCorner ? 1 : 0;
      c.spanSum += r.hi - r.lo;
      c.spanMax = std::max(c.spanMax, r.hi - r.lo);
    }
  }
  return s;
}

void printFaceStatLine(const char *name, const CatFaceStat &r)
{
  std::printf("F %-10s %6d %6d %6d %7.2f/%7.2f %6d\n", name, r.faces, r.bridges, r.flats,
              r.bridges > 0 ? r.spanSum / r.bridges : 0.0, r.spanMax, r.bridgesWithBed);
}

void printFaceBlock(const std::array<CatFaceStat, kGeoCatCount> &s)
{
  std::printf("=== faces: F category nFaces nBridge nFlat bridgeSpan mean/max(m) nBridgeWithBedCorner ===\n");
  CatFaceStat tot;
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    const CatFaceStat &r = s[static_cast<std::size_t>(c)];
    printFaceStatLine(geoCatName(static_cast<GeoCat>(c)), r);
    tot.faces += r.faces;
    tot.bridges += r.bridges;
    tot.flats += r.flats;
    tot.bridgesWithBed += r.bridgesWithBed;
    tot.spanSum += r.spanSum;
    tot.spanMax = std::max(tot.spanMax, r.spanMax);
  }
  printFaceStatLine("TOTAL", tot);
}

// Naive error the category owns, and the part of it sitting on bridge faces. Category comes from
// the NODE's world position (the scoreboard's own rule) so the rows compare row-for-row with #131.
struct ErrRow
{
  int n = 0;
  double sumAbs = 0.0;
  int nBridge = 0;
  double sumAbsBridge = 0.0;
  int nFlat = 0;
  double sumAbsFlat = 0.0;
};

std::array<ErrRow, kGeoCatCount> auditError(const ProbeEnv &env, const std::vector<FaceRec> &recs,
                                            const NodeCategorizer &cat, int stride)
{
  std::array<ErrRow, kGeoCatCount> rows{};
  forEachInHullTruthNode(env.mesh, env.truth, stride,
                         [&](int face, Point q, int i, int j)
                         {
                           const double err = std::fabs(baryDepth(env.mesh.tin, face, q) - env.truth.at(i, j));
                           ErrRow &row = rows[static_cast<std::size_t>(cat(env.truth.worldX(i), env.truth.worldY(j)))];
                           const FaceRec &fr = recs[static_cast<std::size_t>(face)];
                           ++row.n;
                           row.sumAbs += err;
                           row.nBridge += fr.bridge ? 1 : 0;
                           row.sumAbsBridge += fr.bridge ? err : 0.0;
                           row.nFlat += fr.flat ? 1 : 0;
                           row.sumAbsFlat += fr.flat ? err : 0.0;
                         });
  return rows;
}

void printErrorBlock(const std::array<ErrRow, kGeoCatCount> &rows)
{
  double total = 0.0;
  int totalN = 0;
  for (const ErrRow &r : rows)
  {
    total += r.sumAbs;
    totalN += r.n;
  }
  const double denom = total > 0.0 ? total : 1.0;
  std::printf("=== error (naive vs truth): E category n mean|err| sumAbs shareOfField%% "
              "| onBridgeFaces: n sumAbs share%% | onFlatFaces: n sumAbs share%% ===\n");
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    const ErrRow &r = rows[static_cast<std::size_t>(c)];
    std::printf("E %-10s %7d %7.3f %10.1f %6.2f%% | %7d %10.1f %6.2f%% | %7d %10.1f %6.2f%%\n",
                geoCatName(static_cast<GeoCat>(c)), r.n, r.n > 0 ? r.sumAbs / r.n : 0.0, r.sumAbs,
                100.0 * r.sumAbs / denom, r.nBridge, r.sumAbsBridge, 100.0 * r.sumAbsBridge / denom, r.nFlat,
                r.sumAbsFlat, 100.0 * r.sumAbsFlat / denom);
  }
  std::printf("E %-10s %7d %7.3f %10.1f\n", "TOTAL", totalN, totalN > 0 ? total / totalN : 0.0, total);
}

// WHERE along the channel does the bed error live? #139 §1 inferred "at the entrance" from a single
// y=70 cut; the channel-family categories (thalweg/flat/channel) run the whole length of the cut, so
// an entrance-localized defect and a channel-wide one are told apart only by banding the error in y.
void printChannelBands(const ProbeEnv &env, const NodeCategorizer &cat, int stride, double bandM)
{
  const int bands = static_cast<int>(env.truth.worldY(env.truth.ny() - 1) / bandM) + 1;
  std::vector<int> n(static_cast<std::size_t>(bands), 0);
  std::vector<double> sum(static_cast<std::size_t>(bands), 0.0);
  forEachInHullTruthNode(env.mesh, env.truth, stride,
                         [&](int face, Point q, int i, int j)
                         {
                           const double wy = env.truth.worldY(j);
                           const GeoCat c = cat(env.truth.worldX(i), wy);
                           const std::size_t b = static_cast<std::size_t>(wy / bandM);
                           if (b < n.size() && (c == GeoCat::Flat || c == GeoCat::Channel || c == GeoCat::ThalwegAxis))
                           {
                             ++n[b];
                             sum[b] += std::fabs(baryDepth(env.mesh.tin, face, q) - env.truth.at(i, j));
                           }
                         });
  std::printf("=== channel-family (thalweg+flat+channel) error by y band: Y y0 y1 n sumAbs mean|err| ===\n");
  for (std::size_t b = 0; b < n.size(); ++b)
  {
    if (n[b] > 0)
    {
      std::printf("Y %6.0f %6.0f %7d %9.1f %7.3f\n", static_cast<double>(b) * bandM, static_cast<double>(b + 1) * bandM,
                  n[b], sum[b], sum[b] / n[b]);
    }
  }
}

// PRODUCTION CLASSIFIER vs ANALYTIC TRUTH, per face (#139 L2 opener, author 2026-07-18: "убедись
// сначала, что ты правильно определяешь синтетический канал"). Rows = classifyAll's label, columns =
// categorizeV2Node of the same face centroid. The diagonal-ish cell (Channel x channel-family) is the
// recognition rate; everything off it is the confusion the eye saw in /view. Counts only.
void printClassifierConfusion(const Stage4Mesh &mesh, const NodeCategorizer &cat)
{
  const ClassifierConfusion m = classifierConfusion(mesh, cat);
  std::printf("=== classifier x analytic (X classifierLabel | per analytic category: count) ===\n");
  std::printf("X %-8s", "label");
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    std::printf(" %9s", geoCatName(static_cast<GeoCat>(c)));
  }
  std::printf("\n");
  for (int l = 0; l < 8; ++l)
  {
    std::printf("X %-8s", featureName(static_cast<BathyFeature>(l)));
    for (int c = 0; c < kGeoCatCount; ++c)
    {
      std::printf(" %9d", m[static_cast<std::size_t>(l)][static_cast<std::size_t>(c)]);
    }
    std::printf("\n");
  }
}

// WHERE the classifier puts its Channel faces, in world coordinates, with the distance from each to
// the analytic channel axis. If those distances are large, the classifier is looking elsewhere; if
// they are small while /view shows the faces at the map edge, the DRAWING is what is broken. This
// block exists to tell those two apart (author 2026-07-18).
void printClassifierChannelFaces(const Stage4Mesh &mesh, const VerifSeabedParams &p, const NodeCategorizer &cat)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  std::printf("=== classifier Channel faces: K cx cy distToAxis analyticCat ===\n");
  int n = 0;
  for (std::size_t f = 0; f < labels.size(); ++f)
  {
    if (labels[f] == BathyFeature::Channel)
    {
      const Point c = faceCentroid(mesh.tin, static_cast<int>(f));
      const double wx = mesh.quant.toWorldX(c.x);
      const double wy = mesh.quant.toWorldY(c.y);
      ++n;
      std::printf("K %8.1f %8.1f %9.1f %s\n", wx, wy, std::fabs(wx - verifChannelAxisX(p, wy)),
                  geoCatName(cat(wx, wy)));
    }
  }
  std::printf("K classifierChannelFaces=%d\n", n);
}

bool inEntranceStrip(const VerifSeabedParams &p, double wx, double wy, double y1)
{
  const double halfWidth = 2.0 * p.bedHalfWidth; // 2x the bed: catches nodes that MISS the cut narrowly
  return wy >= p.coastY && wy <= y1 && std::fabs(wx - verifChannelAxisX(p, wy)) <= halfWidth;
}

// The question #139 §1 left open: does ANY TIN node sample the dredged bed between the shoreline
// and the first axis sounding (y=120)? Every node in the strip is listed with its depth and
// analytic category; bedNodesInStrip==0 is the finding, not an empty result.
void printEntranceNodes(const Stage4Mesh &mesh, const VerifSeabedParams &p, const NodeCategorizer &cat, double y1)
{
  std::printf("=== entrance strip nodes: N x y depth cat  (|x-axis| <= %.0f m, y in [%.0f, %.0f]) ===\n",
              2.0 * p.bedHalfWidth, p.coastY, y1);
  const std::vector<Point> &vs = mesh.tin.ct.mesh.vertices;
  int bed = 0;
  for (std::size_t v = 0; v < vs.size(); ++v)
  {
    const double wx = mesh.quant.toWorldX(vs[v].x);
    const double wy = mesh.quant.toWorldY(vs[v].y);
    if (inEntranceStrip(p, wx, wy, y1))
    {
      const GeoCat c = cat(wx, wy);
      bed += (c == GeoCat::Flat || c == GeoCat::ThalwegAxis) ? 1 : 0;
      std::printf("N %8.1f %8.1f %8.3f %s\n", wx, wy, mesh.tin.depth[v], geoCatName(c));
    }
  }
  std::printf("N bedNodesInStrip=%d\n", bed);
}

void printEntranceBridges(const std::vector<FaceRec> &recs, const VerifSeabedParams &p, double y1)
{
  std::printf("=== entrance bridge faces: B cx cy lo hi span cat bedCorner ===\n");
  int n = 0;
  for (const FaceRec &r : recs)
  {
    if (r.bridge && inEntranceStrip(p, r.cx, r.cy, y1))
    {
      ++n;
      std::printf("B %8.1f %8.1f %7.3f %7.3f %6.2f %-10s %d\n", r.cx, r.cy, r.lo, r.hi, r.hi - r.lo, geoCatName(r.cat),
                  r.bedCorner ? 1 : 0);
    }
  }
  std::printf("B entranceBridgeFaces=%d\n", n);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2 || std::string(argv[1]) != "v2")
  {
    std::fprintf(stderr, "usage: %s v2 [stride] [stripY1]   (v2 only: needs the analytic categorizer + truth)\n",
                 argv[0]);
    return 2;
  }
  const Args a = parseArgs(argc, argv);
  LabScene sc = buildLabScene("v2");
  const WallField wf = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ProbeEnv env{sc.mesh, wf, ll, sc.truth};
  const VerifSeabedParams p;
  const NodeCategorizer cat = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };

  std::printf("=== bridge_audit: scene=v2 stride=%d faces=%zu nodes=%zu stripY1=%.0f ===\n", a.stride,
              sc.mesh.tin.ct.mesh.triangles.size(), sc.mesh.tin.ct.mesh.vertices.size(), a.stripY1);
  const std::vector<FaceRec> recs = auditFaces(env, cat);
  printFaceBlock(faceStats(recs));
  printErrorBlock(auditError(env, recs, cat, a.stride));
  printChannelBands(env, cat, a.stride, 100.0);
  printClassifierConfusion(sc.mesh, cat);
  printClassifierChannelFaces(sc.mesh, p, cat);
  printEntranceNodes(sc.mesh, p, cat, a.stripY1);
  printEntranceBridges(recs, p, a.stripY1);
  return 0;
}
