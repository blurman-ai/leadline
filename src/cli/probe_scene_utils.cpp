#include "cli/probe_scene_utils.h"

#include <array>
#include <vector>

#include "chart.h"
#include "truth_field.h"

namespace leadline::cli
{
namespace
{

void emitLandLayer(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m)
{
  std::vector<leadline::Vec3> land;
  for (const leadline::LandArea &a : m.chart.land)
  {
    for (const leadline::Segment &seg : a.boundary)
    {
      land.push_back({m.quant.toWorldX(seg.a.x), m.quant.toWorldY(seg.a.y), 0.0});
      land.push_back({m.quant.toWorldX(seg.b.x), m.quant.toWorldY(seg.b.y), 0.0});
    }
  }
  probe.addSegments(land, leadline::Attr{"map/land", "#c2a26b", 2, "coastline"});
}

} // namespace

void emitChartMap(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m)
{
  std::vector<leadline::Vec3> cs;
  for (const leadline::Contour &c : m.chart.contours)
  {
    for (const leadline::Segment &seg : c.segments)
    {
      cs.push_back({m.quant.toWorldX(seg.a.x), m.quant.toWorldY(seg.a.y), c.level});
      cs.push_back({m.quant.toWorldX(seg.b.x), m.quant.toWorldY(seg.b.y), c.level});
    }
  }
  probe.addSegments(cs, leadline::Attr{"map/contours", "#ff5bd0", 0, ""});
  std::vector<leadline::Vec3> snd;
  for (const leadline::Sounding &s : m.chart.soundings)
  {
    if (s.role == leadline::SoundingRole::Cartographic)
    {
      snd.push_back({m.quant.toWorldX(s.pos.x), m.quant.toWorldY(s.pos.y), s.depth});
    }
  }
  probe.addPoints(snd, leadline::Attr{"map/soundings", "#ffd23d", 4, ""});
  emitLandLayer(probe, m);
}

leadline::Surface meshNaiveSurface(const leadline::Stage4Mesh &m, const std::string &name)
{
  leadline::Surface s;
  s.name = name;
  const std::vector<leadline::Point> &vs = m.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < vs.size(); ++i)
  {
    s.verts.push_back({m.quant.toWorldX(vs[i].x), m.quant.toWorldY(vs[i].y)});
    s.z.push_back(m.tin.depth[i]);
  }
  for (const leadline::Triangle &t : m.tin.ct.mesh.triangles)
  {
    s.tris.push_back({t.a, t.b, t.c});
  }
  return s;
}

void emitMeshEdges(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m, const char *layer, const char *color)
{
  std::vector<leadline::Vec3> segs;
  const std::vector<leadline::Point> &vs = m.tin.ct.mesh.vertices;
  const auto w = [&](int i) -> leadline::Vec3
  {
    const std::size_t k = static_cast<std::size_t>(i);
    return {m.quant.toWorldX(vs[k].x), m.quant.toWorldY(vs[k].y), m.tin.depth[k]};
  };
  for (const leadline::Triangle &t : m.tin.ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      segs.push_back(w(e[0]));
      segs.push_back(w(e[1]));
    }
  }
  probe.addSegments(segs, leadline::Attr{layer, color, 0, ""});
}

leadline::Grid buildTruthDemGrid(const leadline::TruthField &truth, int stride)
{
  leadline::Grid dem;
  dem.name = "dem/truth";
  dem.x0 = truth.worldX(0);
  dem.y0 = truth.worldY(0);
  dem.dx = truth.dx() * stride;
  dem.dy = truth.dy() * stride;
  for (int i = 0; i < truth.nx(); i += stride)
  {
    ++dem.nx;
  }
  for (int j = 0; j < truth.ny(); j += stride)
  {
    ++dem.ny;
  }
  for (int j = 0; j < truth.ny(); j += stride)
  {
    for (int i = 0; i < truth.nx(); i += stride)
    {
      dem.z.push_back(truth.at(i, j));
    }
  }
  return dem;
}

} // namespace leadline::cli
