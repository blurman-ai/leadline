// Unit tests for the #195 contour-hinge study: the Stage-4 mask and its P1-kink release rule.

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/chart_forms.h"
#include "interpolate/contour_hinge.h"
#include "interpolate/tension_surface.h"
#include "quantizer.h"
#include "test_harness.h"
#include "tin_build.h"
#include "validate/geometry_check.h"

using namespace leadline;

namespace
{

// Three parallel rungs 10 / 20 / 30 m with a sounding between each pair, on a 0.1 slope, behind a
// coastline. The terrace variant puts the deep sounding and the deep rung at 21 m: the slope flattens
// onto the 20 m rung.
struct HingeFixture
{
  SparseChart chart;
  CdtInput input;
  TinField baseTin;
};

HingeFixture hingeFixture(bool terrace)
{
  HingeFixture f;
  f.chart.scaleX = 1.0;
  f.chart.scaleY = 1.0;
  f.chart.contours.push_back(Contour{10.0, {{{0, 0}, {100, 0}}}});
  f.chart.contours.push_back(Contour{20.0, {{{0, 50}, {100, 50}}}});
  f.chart.contours.push_back(Contour{terrace ? 21.0 : 30.0, {{{0, 100}, {100, 100}}}});
  f.chart.soundings.push_back(Sounding{{50, 25}, 15.0, SoundingRole::Cartographic});
  f.chart.soundings.push_back(Sounding{{50, 75}, terrace ? 21.0 : 25.0, SoundingRole::Cartographic});
  f.chart.walls.push_back(Wall{{{0, -10}, {100, -10}}, WallType::Coastline, 0.0});
  f.input = cdtInputFromChart(f.chart);
  f.baseTin = buildTinField(delaunayConstrained(f.input.nodes, f.input.constraints), f.input.depth);
  return f;
}

// How many of the vertices lying exactly on `level` the mask leaves without the hinge.
int releasedOnLevel(const HingeFixture &f, const std::vector<bool> &hinge, double level)
{
  int released = 0;
  for (std::size_t i = 0; i < hinge.size(); ++i)
  {
    released += (f.input.depth[i] == level && !hinge[i]) ? 1 : 0;
  }
  return released;
}

} // namespace

LL_TEST(contour_hinge_releases_continuing_slope_and_keeps_terrace_kink)
{
  const Quantizer q(1.0, 0.0, 0.0);
  const ContourHingeParams kink{true, 0.5};

  const HingeFixture slope = hingeFixture(false);
  const std::vector<bool> slopeMask = contourHingeMask(slope.input, slope.baseTin, q, kink);
  CHECK(releasedOnLevel(slope, slopeMask, 20.0) == 2); // 0.1 on both sides of the rung: continuation
  CHECK(releasedOnLevel(slope, slopeMask, 10.0) == 0); // hull rung: one face only
  CHECK(releasedOnLevel(slope, slopeMask, 30.0) == 0);

  const HingeFixture terrace = hingeFixture(true);
  const std::vector<bool> terraceMask = contourHingeMask(terrace.input, terrace.baseTin, q, kink);
  CHECK(releasedOnLevel(terrace, terraceMask, 20.0) == 0); // 0.2 against 0.04: a kink keeps the hinge
}

LL_TEST(contour_hinge_off_is_the_stage4_mask_and_coastline_stays_hinged)
{
  const HingeFixture f = hingeFixture(false);
  const int origN = static_cast<int>(f.input.nodes.size());
  const std::vector<bool> stage4 = contourHingeMask(f.input, f.baseTin, Quantizer(1.0, 0.0, 0.0), {});
  CHECK(stage4 == constrainedVertexMask(f.input, origN));
  CHECK(countReleasedHinges(stage4, f.input, origN) == 0);

  const std::vector<bool> kink = contourHingeMask(f.input, f.baseTin, Quantizer(1.0, 0.0, 0.0), {true, 0.5});
  CHECK(countReleasedHinges(kink, f.input, origN) == 2);
  for (std::size_t i = 0; i < kink.size(); ++i)
  {
    if (f.input.wallNode[i])
    {
      CHECK(kink[i]);
    }
  }
}

LL_TEST(tension_surface_kink_hinges_release_through_the_solve_and_keep_originals)
{
  const HingeFixture f = hingeFixture(false);
  TensionSurfaceParams p;
  p.minSpacingM = 10.0;
  p.maxSpacingM = 25.0; // faces are ~60 m wide: force free vertices, or the solve is skipped entirely
  p.maxFreeNodes = 600;
  p.odtIters = 2;
  p.harmonicWarmIters = 40;
  p.pcgIters = 60;
  p.contourKinkHinges = true;
  const TensionSurfaceResult a = buildTensionSurface(f.baseTin, f.input, f.chart, classifyChart(f.baseTin, f.chart), p);
  const TensionSurfaceResult b = buildTensionSurface(f.baseTin, f.input, f.chart, classifyChart(f.baseTin, f.chart), p);
  CHECK(a.stats.freeNodes > 0);
  CHECK(a.stats.hingeReleasedVertices == 2);
  CHECK(a.input.nodes == b.input.nodes);
  CHECK(a.input.depth == b.input.depth);
  CHECK(std::equal(f.input.nodes.begin(), f.input.nodes.end(), a.input.nodes.begin()));
  CHECK(std::equal(f.input.depth.begin(), f.input.depth.end(), a.input.depth.begin()));
  const CdtLegality legal = cdtLegality(a.tin.ct);
  CHECK(legal.inverted == 0 && legal.badIncidence == 0 && legal.missingConstraints == 0);
}

namespace
{

// Sets an environment variable for its scope and restores what was there.
class EnvScope
{
public:
  EnvScope(const char *name, const std::string &value) : name_(name)
  {
    const char *old = std::getenv(name);
    had_ = old != nullptr;
    if (had_)
    {
      old_ = old;
    }
    ::setenv(name, value.c_str(), 1);
  }
  ~EnvScope()
  {
    if (had_)
    {
      ::setenv(name_, old_.c_str(), 1);
    }
    else
    {
      ::unsetenv(name_);
    }
  }
  EnvScope(const EnvScope &) = delete;
  EnvScope &operator=(const EnvScope &) = delete;

private:
  const char *name_;
  bool had_ = false;
  std::string old_;
};

std::vector<std::string> readLines(const std::filesystem::path &path)
{
  std::ifstream is(path);
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(is, line))
  {
    lines.push_back(line);
  }
  return lines;
}

} // namespace

LL_TEST(contour_hinge_evidence_file_lists_constrained_vertices_and_release_file_overrides)
{
  const HingeFixture f = hingeFixture(false);
  const Quantizer q(1.0, 0.0, 0.0);
  const int origN = static_cast<int>(f.input.nodes.size());
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "leadline_contour_hinge_test";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);

  // LL_HINGE_DIAG: one row per constrained vertex, all hinged, the coastline marked as a wall.
  {
    const EnvScope diag("LL_HINGE_DIAG", (dir / "hinge").string());
    const std::vector<bool> stage4 = contourHingeMask(f.input, f.baseTin, q, {});
    CHECK(countReleasedHinges(stage4, f.input, origN) == 0);
  }
  const std::vector<std::string> rows = readLines(dir / "hinge.hinge.tsv");
  int constrained = 0;
  for (const bool c : constrainedVertexMask(f.input, origN))
  {
    constrained += c ? 1 : 0;
  }
  CHECK(rows.size() == static_cast<std::size_t>(constrained) + 1);
  CHECK(rows.front() == "node\twx\twy\tcls\tlevel\tknown\tcont\tkinkmin\tgsh\tgdp\trelease");
  bool sawWall = false;
  for (std::size_t r = 1; r < rows.size(); ++r)
  {
    CHECK(rows[r].substr(rows[r].size() - 2) == "\t0");
    sawWall = sawWall || rows[r].find("\twall\t") != std::string::npos;
  }
  CHECK(sawWall);

  // LL_HINGE_RELEASE: `node` and `release` columns decide, whatever the rule would do.
  {
    std::ofstream os(dir / "rung.tsv");
    os << "node\trelease\n";
    for (std::size_t i = 0; i < f.input.depth.size(); ++i)
    {
      if (f.input.depth[i] == 20.0)
      {
        os << i << "\t1\n";
      }
    }
  }
  {
    std::ofstream os(dir / "all.tsv");
    os << "node\trelease\n";
    for (std::size_t i = 0; i < f.input.depth.size(); ++i)
    {
      os << i << "\t0\n";
    }
  }
  {
    const EnvScope release("LL_HINGE_RELEASE", (dir / "rung.tsv").string());
    const std::vector<bool> oracle = contourHingeMask(f.input, f.baseTin, q, {});
    CHECK(countReleasedHinges(oracle, f.input, origN) == 2);
    CHECK(releasedOnLevel(f, oracle, 20.0) == 2);
  }
  {
    const EnvScope release("LL_HINGE_RELEASE", (dir / "all.tsv").string());
    const std::vector<bool> forced = contourHingeMask(f.input, f.baseTin, q, {true, 0.5});
    CHECK(countReleasedHinges(forced, f.input, origN) == 0);
  }
  std::filesystem::remove_all(dir);
}
