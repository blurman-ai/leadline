#include "export/viewer_data.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/confidence.h"
#include "geomorph/slope.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

struct RefineCtx
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  double dRef;
  int k;
  const std::vector<int> &liftOf;     // base-face -> индекс pit-лифта (тальвег), -1 если нет
  const std::vector<BankLift> &lifts; // deep-якоря (только !isBank — дно канала)
};

ViewerPt nodeWorld(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

// Одна вершина решётки грани f с барицентрикой (l0,l1,l2): мировая позиция + сэмпл обеих
// поверхностей и confidence в соответствующей точке сетки.
ViewerVertex latticeVertex(const RefineCtx &c, int f, const std::array<ViewerPt, 3> &corner,
                           const std::array<double, 3> &l)
{
  const double wx = l[0] * corner[0][0] + l[1] * corner[1][0] + l[2] * corner[2][0];
  const double wy = l[0] * corner[0][1] + l[1] * corner[1][1] + l[2] * corner[2][1];
  const Point q = c.mesh.quant.toGrid(wx, wy);
  const double zn = baryDepth(c.mesh.tin, f, q);
  const double zg = geomorphDepthAt(c.mesh, c.wf, f, q);
  // Слой тальвега: наив + прогиб к deep-якорю (реюз bankDomeAt — он P1-наив-базовый). Наив не трогаем.
  const int li = c.liftOf[static_cast<std::size_t>(f)];
  const double zt = li >= 0 ? bankDomeAt(c.mesh.tin, c.lifts[static_cast<std::size_t>(li)], q) : zn;
  return ViewerVertex{wx, wy, zn, zg, zt, confidenceAt(c.mesh.tin, f, q, c.dRef)};
}

// Суб-треугольники барицентрической решётки размера k по узлам id[(i,j)].
void emitSubTris(int k, const std::vector<int> &id, ViewerData &data)
{
  const auto at = [&](int a, int b) { return id[static_cast<std::size_t>(a * (k + 1) + b)]; };
  for (int i = 0; i < k; ++i)
  {
    for (int j = 0; j < k - i; ++j)
    {
      data.tris.push_back({at(i, j), at(i + 1, j), at(i, j + 1)});
      if (i + j < k - 1)
      {
        data.tris.push_back({at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
      }
    }
  }
}

// Наклон (мировой угол) и compass-экспозиция базовой грани f, продублированные на каждый её
// под-треугольник [fromTri, end). faceSlope даёт градиент в grid-единицах — домножаем на scale
// (сетки-на-метр) для мирового угла, иначе slope ≈0 везде; aspect масштаб-инвариантен.
void emitFaceSlope(const RefineCtx &c, int f, std::size_t fromTri, ViewerData &data)
{
  const FaceSlope fs = faceSlope(c.mesh.tin, f);
  const double worldGrad = std::sqrt(fs.dzdx * fs.dzdx + fs.dzdy * fs.dzdy) * c.mesh.quant.scale();
  const double slopeDeg = std::atan(worldGrad) * 180.0 / kPi;
  for (std::size_t s = fromTri; s < data.tris.size(); ++s)
  {
    data.triSlopeDeg.push_back(slopeDeg);
    data.triAspectDeg.push_back(fs.aspect);
  }
}

// Разбить грань f на k×k под-треугольников; вершины/треугольники дописываются в data.
void appendFace(const RefineCtx &c, int f, ViewerData &data)
{
  const Triangle &t = c.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = c.mesh.tin.ct.mesh.vertices;
  const std::array<ViewerPt, 3> corner = {nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.a)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.b)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.c)])};
  const int k = c.k;
  std::vector<int> id(static_cast<std::size_t>((k + 1) * (k + 1)), -1);
  for (int i = 0; i <= k; ++i)
  {
    for (int j = 0; j <= k - i; ++j)
    {
      id[static_cast<std::size_t>(i * (k + 1) + j)] = static_cast<int>(data.surface.size());
      const double l1 = static_cast<double>(i) / k;
      const double l2 = static_cast<double>(j) / k;
      data.surface.push_back(latticeVertex(c, f, corner, {1.0 - l1 - l2, l1, l2}));
    }
  }
  const std::size_t before = data.tris.size();
  emitSubTris(k, id, data);
  emitFaceSlope(c, f, before, data);
}

void collectEdges(const Stage4Mesh &mesh, ViewerData &data)
{
  const std::vector<Point> &verts = mesh.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < verts.size(); ++i)
  {
    data.tinNodes.push_back(nodeWorld(mesh.quant, verts[i]));
    data.tinNodeZ.push_back(mesh.tin.depth[i]);
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const int o = he[static_cast<std::size_t>(h)].origin;
    const int d = halfEdgeDest(mesh.dcel, h);
    if (he[static_cast<std::size_t>(h)].twin != -1 && o > d)
    {
      continue; // внутреннее ребро эмитим один раз (по меньшему origin)
    }
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    data.edges.push_back({o, d, e.wall ? 2 : (e.constrained ? 1 : 0)});
  }
}

void collectSparse(const Stage4Mesh &mesh, ViewerData &data)
{
  const Quantizer &q = mesh.quant;
  for (const Contour &c : mesh.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      data.contours.push_back({q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level});
    }
  }
  for (const Sounding &s : mesh.chart.soundings)
  {
    data.soundings.push_back({q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), s.depth});
  }
  for (const Wall &w : mesh.chart.walls)
  {
    std::vector<ViewerPt> line;
    for (const Point &p : w.line)
    {
      line.push_back(nodeWorld(q, p));
    }
    data.walls.push_back(std::move(line));
  }
}

void collectTruth(const TruthField &truth, int stride, ViewerData &data)
{
  GridSpec s = truth.spec();
  GridSpec out{0, 0, s.x0, s.y0, s.dx * stride, s.dy * stride};
  for (int j = 0; j < truth.ny(); j += stride)
  {
    out.ny += 1;
    int cols = 0;
    for (int i = 0; i < truth.nx(); i += stride)
    {
      data.truthZ.push_back(truth.at(i, j));
      cols += 1;
    }
    out.nx = cols;
  }
  data.truthSpec = out;
}

void computeBbox(ViewerData &data)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (const ViewerVertex &v : data.surface)
  {
    b[0] = std::min(b[0], v.x);
    b[1] = std::max(b[1], v.x);
    b[2] = std::min(b[2], v.y);
    b[3] = std::max(b[3], v.y);
    b[4] = std::min({b[4], v.zNaive, v.zGeo, v.zThal});
    b[5] = std::max({b[5], v.zNaive, v.zGeo, v.zThal});
  }
  data.bbox = b;
}

} // namespace

ViewerData buildViewerData(const Stage4Mesh &mesh, const TruthField &truth, int refine, int truthStride)
{
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  std::vector<int> liftOf(mesh.tin.ct.mesh.triangles.size(), -1);
  for (std::size_t i = 0; i < lifts.size(); ++i)
  {
    if (!lifts[i].isBank) // только ямы (дно канала) — слой тальвега; банки = отдельный слой (позже)
    {
      liftOf[static_cast<std::size_t>(lifts[i].face)] = static_cast<int>(i);
    }
  }
  const RefineCtx ctx{mesh, wf, referenceScale(mesh.tin), std::max(1, refine), liftOf, lifts};
  ViewerData data;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    appendFace(ctx, f, data);
  }
  collectEdges(mesh, data);
  collectSparse(mesh, data);
  collectTruth(truth, std::max(1, truthStride), data);
  computeBbox(data);
  return data;
}

} // namespace leadline
