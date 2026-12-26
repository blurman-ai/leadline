#include "debug/probe.h"

#include <algorithm>
#include <utility>

namespace leadline
{

Primitive Probe::stamp(Kind k, std::vector<Vec3> pts, const Attr &a) const
{
  return Primitive{k, std::move(pts), a.layer, stage_, a.color, a.label, a.size};
}

void Probe::addPoints(const std::vector<Vec3> &pts, const Attr &a) { record(stamp(Kind::Points, pts, a)); }

void Probe::addLine(const Vec3 &from, const Vec3 &to, const Attr &a) { record(stamp(Kind::Line, {from, to}, a)); }

void Probe::addSegments(const std::vector<Vec3> &pts, const Attr &a) { record(stamp(Kind::Line, pts, a)); }

void Probe::addSegments(const std::vector<Vec3> &pts, const Attr &a, const SegmentConfidence &confidence)
{
  Primitive p = stamp(Kind::Line, pts, a);
  p.confidence = confidence;
  record(p);
}

void Probe::addPolyline(const std::vector<Vec3> &pts, const Attr &a) { record(stamp(Kind::Polyline, pts, a)); }

void Probe::addArrow(const Vec3 &from, const Vec3 &to, const Attr &a) { record(stamp(Kind::Arrow, {from, to}, a)); }

void Probe::addFaces(const std::vector<Vec3> &tris, const Attr &a) { record(stamp(Kind::Faces, tris, a)); }

void Probe::addLabel(const Vec3 &at, const Attr &a) { record(stamp(Kind::Label, {at}, a)); }

void Probe::addSurface(Surface s)
{
  s.stage = stage_;
  record(s);
}

void Probe::addGrid(Grid g)
{
  g.stage = stage_;
  record(g);
}

void Probe::landmark(std::string_view name, Vec3 at, double radius) { record(Landmark{std::string(name), at, radius}); }

StageScope Probe::stage(std::string_view name)
{
  noteStage(name);
  std::string prev = std::exchange(stage_, std::string(name));
  return StageScope(*this, std::move(prev));
}

StageScope::StageScope(Probe &p, std::string prev) : probe_(&p), prev_(std::move(prev)) {}

StageScope::~StageScope() { probe_->stage_ = std::move(prev_); }

void SceneProbe::noteStage(std::string_view name)
{
  const std::string s(name);
  if (std::find(scene_.stages.begin(), scene_.stages.end(), s) == scene_.stages.end())
  {
    scene_.stages.push_back(s);
  }
}

Probe &nullProbe()
{
  static NullProbe instance;
  return instance;
}

} // namespace leadline
