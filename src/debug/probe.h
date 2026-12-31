#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace leadline
{

// Debug-draw probe (085): pipeline during execution draws debug primitives itself via
// injected reference, like a logger. Instrumentation does NOT affect pipeline output (NullProbe —
// no-op default, execution is byte-identical) and does not become a core dependency (predicates/dcel/cdt
// know nothing of probe — only wrapper stages and geomorph operators do). Coordinates — WORLD (z = depth,
// like soundings); probe does not round, originals are exact. Viewer applies its pos()/vexag.

using Vec3 = std::array<double, 3>; // [x, y, depth] in world coordinates
using Vec2 = std::array<double, 2>; // [x, y] in world coordinates

enum class Kind
{
  Points,
  Line,
  Polyline,
  Arrow,
  Faces, // pts grouped by threes — one triangle per triple
  Label
};

// Primitive attributes. layer in format "group/name" -> viewer builds checkbox tree itself.
struct Attr
{
  std::string layer;
  std::string color = "#ffffff";
  double size = 0;   // 0 = viewer default
  std::string label; // caption (depth, feature name); empty = none
};

// One drawn primitive (passive data carrier). Order in DebugScene = call order.
// #257, for isobaths: what holds every segment (two points each). All empty or all aligned.
struct SegmentConfidence
{
  std::vector<double> mean;
  std::vector<double> min;
  std::vector<double> evidence; // evidence_class.h
};

struct Primitive
{
  Kind kind;
  std::vector<Vec3> pts;
  std::string layer;
  std::string stage; // source stage (scope probe.stage(...))
  std::string color;
  std::string label;
  double size = 0;
  SegmentConfidence confidence{};
};

// The support halfway between vertices a and b (#315).
struct SupportMidpoint
{
  int a = 0;
  int b = 0;
  double support = 0.0;
};

// One NAMED surface = one layer (085: code adds named entities, they are the layers).
// Indexed mesh + per-vertex depth z; viewer renders color by depth. Each surface
// (naive/geomorph/thalweg/...) is emitted separately via addSurface — viewer only renders list.
struct Surface
{
  std::string name;  // name-layer, format "group/name" ("surface/geomorph")
  std::string stage; // source stage
  std::vector<Vec2> verts;
  std::vector<std::array<int, 3>> tris;
  std::vector<double> z; // per-vertex depth
  // Product uncertainty (#171), index-aligned with verts/z; empty means no measured confidence.
  // Serialized as the #179 wire-contract attribute `_CONFIDENCE`.
  std::vector<double> confidence;
  // #315: how near the charted depths are, per vertex, without classes; `_SUPPORT`. Empty or aligned.
  std::vector<double> support;
  // Where a straight line between two vertices misses it; the k-th one is vertex verts.size() + k for those after it.
  // `_SUPPORT_MIDPOINTS`, export/support_midpoints.h.
  std::vector<SupportMidpoint> supportMidpoints;
  // #257: evidence class per vertex, confidence and class per triangle; `_EVIDENCE`, `_FACE_CONFIDENCE`,
  // `_FACE_EVIDENCE`. All empty or all aligned.
  std::vector<double> evidence;
  std::vector<double> faceConfidence;
  std::vector<double> faceEvidence;
  // Flat tint ("#rrggbb"). EMPTY = colour by depth, the default every scene used before this field
  // existed. Set it only to tell OVERLAPPING surfaces apart by identity (before vs after) — depth
  // colouring reads the terrain and stays the better default when one surface is shown alone.
  std::string color;
};

// Regular grid (raster/heightfield) = one layer. Compact: z[] only (row-major j*nx+i), no
// verts/tris — viewer triangulates on the fly. For demo/reference, simpler to send/store than Surface.
// (This is DISPLAY/reference, not pipeline input — raster as primary structure remains banned.)
struct Grid
{
  std::string name; // "group/name"
  std::string stage;
  int nx = 0;
  int ny = 0;
  double x0 = 0;
  double y0 = 0;
  double dx = 0;
  double dy = 0;
  std::vector<double> z; // depth at nodes, row-major (j*nx + i)
};

// Landmark "fly here": world point of feature + coverage radius. Viewer frames the camera (see task 085).
struct Landmark
{
  std::string name;
  Vec3 at;
  double radius;
};

// Accumulated execution scene (passive data carrier). Deterministic: fixed order.
struct DebugScene
{
  std::vector<std::string> stages; // appearance order (for timeline)
  std::vector<Landmark> landmarks;
  std::vector<Surface> surfaces;
  std::vector<Grid> grids;
  std::vector<Primitive> prims;
};

class StageScope;

// Abstract sink. Public add*-methods stamp the current stage and forward to protected hooks
// (NVI): subclass overrides only record/noteStage.
class Probe
{
public:
  virtual ~Probe() = default;

  void addPoints(const std::vector<Vec3> &pts, const Attr &a);
  void addLine(const Vec3 &from, const Vec3 &to, const Attr &a);
  void addSegments(const std::vector<Vec3> &pts, const Attr &a); // pts by pairs -> segments (wireframe)
  void addSegments(const std::vector<Vec3> &pts, const Attr &a, const SegmentConfidence &confidence);
  void addPolyline(const std::vector<Vec3> &pts, const Attr &a);
  void addArrow(const Vec3 &from, const Vec3 &to, const Attr &a);
  void addFaces(const std::vector<Vec3> &tris, const Attr &a); // tris.size() % 3 == 0
  void addLabel(const Vec3 &at, const Attr &a);                // text in a.label
  void addSurface(Surface s);                                  // one named surface = one layer
  void addGrid(Grid g);                                        // regular grid (raster) = one layer

  void landmark(std::string_view name, Vec3 at, double radius);
  [[nodiscard]] StageScope stage(std::string_view name); // RAII scope of current stage

protected:
  virtual void record(const Primitive &p) = 0;
  virtual void record(const Landmark &l) = 0;
  virtual void record(const Surface &s) = 0;
  virtual void record(const Grid &g) = 0;
  virtual void noteStage(std::string_view name) = 0;

private:
  [[nodiscard]] Primitive stamp(Kind k, std::vector<Vec3> pts, const Attr &a) const;
  std::string stage_;
  friend class StageScope;
};

// RAII: sets probe's current stage for lifetime, restores previous on destruction.
class StageScope
{
public:
  ~StageScope();
  StageScope(const StageScope &) = delete;
  StageScope &operator=(const StageScope &) = delete;

private:
  StageScope(Probe &p, std::string prev);
  friend class Probe;
  Probe *probe_;
  std::string prev_;
};

// No-op default: with it, pipeline is byte-identical to execution without probe.
class NullProbe final : public Probe
{
protected:
  void record(const Primitive &) override {}
  void record(const Landmark &) override {}
  void record(const Surface &) override {}
  void record(const Grid &) override {}
  void noteStage(std::string_view) override {}
};

// Accumulates primitives/landmarks in DebugScene for later export.
class SceneProbe final : public Probe
{
public:
  [[nodiscard]] const DebugScene &scene() const { return scene_; }

protected:
  void record(const Primitive &p) override { scene_.prims.push_back(p); }
  void record(const Landmark &l) override { scene_.landmarks.push_back(l); }
  void record(const Surface &s) override { scene_.surfaces.push_back(s); }
  void record(const Grid &g) override { scene_.grids.push_back(g); }
  void noteStage(std::string_view name) override;

private:
  DebugScene scene_;
};

// Global no-op probe for default arguments (stateless -> deterministic, safe to share).
[[nodiscard]] Probe &nullProbe();

} // namespace leadline
