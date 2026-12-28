// #238: source-evidence channel-axis detector on analytic analysis grids.
// #250: full-output golden characterization, so a refactor cannot change the axes silently.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "geomorph/channel_axes.h"
#include "geomorph/channel_axes_chart.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline::channels;

namespace
{

// Plain 6 m bed, dx 10 m, 200 x 160 cells. `channel`: a straight channel 120 m wide, 4 m deep,
// along y = 800 m from the left grid edge (open there) to x = 1500 m. `pit`: the same trough closed
// at both ends (x 600..1200 m). Soundings every 60 m along the axis and on the banks.
AnalysisGrid makeGrid(bool channel, double xEnd, double xStart, ChartSources &src)
{
  AnalysisGrid g;
  g.nx = 200, g.ny = 160, g.dx = 10.0;
  g.z.resize(static_cast<std::size_t>(g.nx) * g.ny);
  const auto depthAt = [&](double x, double y)
  {
    const double along = x < xStart ? xStart - x : (x > xEnd ? x - xEnd : 0.0);
    const double d = std::hypot(along, y - 800.0);
    const double cut = std::max(0.0, 4.0 - std::max(0.0, d - 30.0) * (4.0 / 30.0));
    return 6.0 + (channel ? cut : 0.0);
  };
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
      g.z[static_cast<std::size_t>(j) * g.nx + i] = depthAt(i * g.dx, j * g.dx);
  for (double x = 0; x <= 1990; x += 60)
    for (double y : {800.0, 600.0, 1000.0})
      src.soundings.push_back({x, y, depthAt(x, y)});
  return g;
}

// Two collinear open channel pieces, x <= 650 m and x >= 850 m, with flat but finite seabed in
// between. Soundings constrain both pieces and the banks, but there is no centre sounding in the gap
// unless `barrier` puts one there.
AnalysisGrid makeBrokenGrid(ChartSources &src, bool barrier)
{
  AnalysisGrid g;
  g.nx = 200, g.ny = 160, g.dx = 10.0;
  g.z.resize(static_cast<std::size_t>(g.nx) * g.ny);
  const auto depthAt = [&](double x, double y)
  {
    const bool trough = x <= 650.0 || x >= 850.0;
    const double d = std::abs(y - 800.0);
    const double cut = trough ? std::max(0.0, 4.0 - std::max(0.0, d - 30.0) * (4.0 / 30.0)) : 0.0;
    return 6.0 + cut;
  };
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
      g.z[static_cast<std::size_t>(j) * g.nx + i] = depthAt(i * g.dx, j * g.dx);
  for (double x = 0; x <= 1990; x += 60)
    for (double y : {800.0, 600.0, 1000.0})
      if (x <= 650.0 || x >= 850.0 || y != 800.0)
        src.soundings.push_back({x, y, depthAt(x, y)});
  if (barrier)
    src.soundings.push_back({750.0, 800.0, 6.0});
  return g;
}

// Adds the 4 m and 8 m isobaths along both banks of the open channel, so the source-bracket path
// (sectionSource) runs on both sides.
void addBankContours(ChartSources &src)
{
  for (double level : {4.0, 8.0})
    for (double y : {740.0, 860.0})
      for (double x = 0; x + 100.0 <= 1500.0; x += 100.0)
      {
        src.contourSegs.push_back({x, y, x + 100.0, y});
        src.contourLevel.push_back(level);
      }
}

// Every field of every axis: a refactor that changes a status, a width, a bracket or a point order
// fails the golden. 12 significant digits pin the values without depending on the last-bit rounding
// of a particular compiler or libm.
std::string serializeAxes(const std::vector<ChannelAxis> &axes)
{
  std::ostringstream os;
  os << std::setprecision(12);
  os << "axes " << axes.size() << "\n";
  for (const ChannelAxis &a : axes)
  {
    os << "AXIS " << a.points.size() << "\n";
    for (std::size_t k = 0; k < a.points.size(); ++k)
    {
      const SectionEvidence &e = a.evidence[k];
      os << a.points[k][0] << " " << a.points[k][1] << " " << a.widthM[k] << " " << static_cast<int>(e.status)
         << " margin=" << e.marginM << " cz=" << e.centerZ << " lz=" << e.leftZ << " rz=" << e.rightZ
         << " thr=" << e.thresholdM << " relief=" << e.reliefM << " bracket=" << e.bracketLevel
         << " nCentre=" << e.nCentreSoundings << " bridged=" << e.bridged << " extended=" << e.extended
         << " comp=" << e.bracketComp[0] << "," << e.bracketComp[1] << "\n";
    }
  }
  return os.str();
}

void printFirstDiff(const std::string &expected, const std::string &actual)
{
  std::istringstream e(expected), a(actual);
  std::string le, la;
  int line = 0;
  while (std::getline(e, le) && std::getline(a, la))
  {
    ++line;
    if (le != la)
    {
      std::printf("    golden line %d differs\n    expected: %s\n    actual:   %s\n", line, le.c_str(), la.c_str());
      return;
    }
  }
  std::printf("    golden length differs: expected %zu bytes, actual %zu\n", expected.size(), actual.size());
}

void checkGolden(const char *name, const std::string &actual)
{
  const std::string path = std::string(LEADLINE_FIXTURES_DIR "/golden/") + name;
  if (std::getenv("LL_UPDATE_GOLDEN") != nullptr)
  {
    std::ofstream out(path);
    out << actual;
    std::printf("    updated %s\n", path.c_str());
    return;
  }
  std::ifstream in(path);
  REQUIRE(in.good());
  std::ostringstream buf;
  buf << in.rdbuf();
  if (buf.str() != actual)
    printFirstDiff(buf.str(), actual);
  CHECK(buf.str() == actual);
}

} // namespace

LL_TEST(channel_axes_open_channel_found)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  const std::vector<ChannelAxis> axes = detectChannelAxes(g, src);
  REQUIRE(!axes.empty());
  int supported = 0;
  double maxOff = 0.0;
  for (const ChannelAxis &a : axes)
    for (std::size_t k = 0; k < a.points.size(); ++k)
      if (a.evidence[k].status == SectionStatus::Supported)
      {
        ++supported;
        maxOff = std::max(maxOff, std::abs(a.points[k][1] - 800.0));
      }
  CHECK(supported >= 60); // >= 600 m of supported axis at 10 m spacing
  CHECK(maxOff <= 20.0);  // the axis sits on the channel centreline (within 2 dx)
}

LL_TEST(channel_axes_bridges_uncharted_finite_gap)
{
  ChartSources src;
  const AnalysisGrid g = makeBrokenGrid(src, false);
  const std::vector<ChannelAxis> axes = detectChannelAxes(g, src);
  REQUIRE(axes.size() == 1);
  bool left = false, right = false;
  double maxStep = 0.0;
  for (std::size_t k = 0; k < axes[0].points.size(); ++k)
  {
    left = left || axes[0].points[k][0] < 650.0;
    right = right || axes[0].points[k][0] > 850.0;
    if (k > 0)
      maxStep = std::max(maxStep, std::hypot(axes[0].points[k][0] - axes[0].points[k - 1][0],
                                             axes[0].points[k][1] - axes[0].points[k - 1][1]));
  }
  CHECK(left && right);
  CHECK(maxStep <= 20.0);
}

LL_TEST(channel_axes_charted_shoal_blocks_gap_bridge)
{
  ChartSources src;
  const AnalysisGrid g = makeBrokenGrid(src, true);
  const std::vector<ChannelAxis> axes = detectChannelAxes(g, src);
  REQUIRE(axes.size() == 2);
  for (const ChannelAxis &a : axes)
  {
    bool left = false, right = false;
    for (const auto &p : a.points)
    {
      left = left || p[0] < 650.0;
      right = right || p[0] > 850.0;
    }
    CHECK(!(left && right));
  }
}

LL_TEST(channel_axes_shoal_contour_blocks_gap_bridge)
{
  ChartSources src;
  const AnalysisGrid g = makeBrokenGrid(src, false);
  src.contourSegs.push_back({750.0, 700.0, 750.0, 900.0});
  src.contourLevel.push_back(6.0);
  const std::vector<ChannelAxis> axes = detectChannelAxes(g, src);
  REQUIRE(axes.size() == 2);
  for (const ChannelAxis &a : axes)
  {
    bool left = false, right = false;
    for (const auto &p : a.points)
    {
      left = left || p[0] < 650.0;
      right = right || p[0] > 850.0;
    }
    CHECK(!(left && right));
  }
}

LL_TEST(channel_axes_flat_bed_has_none)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(false, 1500.0, -1e9, src);
  CHECK(detectChannelAxes(g, src).empty());
}

LL_TEST(channel_axes_closed_pit_rejected)
{
  // Closed elongated pit 600 m long, 120 m wide (aspect 5): class N2/N3, not a channel.
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1200.0, 600.0, src);
  int supported = 0;
  for (const ChannelAxis &a : detectChannelAxes(g, src))
    for (const SectionEvidence &e : a.evidence)
      supported += e.status == SectionStatus::Supported ? 1 : 0;
  CHECK(supported == 0);
}

LL_TEST(channel_axes_tiled_matches_single_tile)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  // one tile covering the grid: identical to the untiled detector
  const std::vector<ChannelAxis> a = detectChannelAxes(g, src);
  const std::vector<ChannelAxis> b = detectChannelAxesTiled(g, src, 400, 0, 2);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
    CHECK(a[i].points.size() == b[i].points.size());
}

LL_TEST(channel_axes_tiled_stitches_axis_across_seams)
{
  // The open channel runs along y = 800 m from x = 0 to 1500 m. 100-cell tiles put a column seam at
  // x = 995 m and a row seam at y = 995 m, so the channel crosses one seam and stays clear of the
  // other. The two tile pieces must come back as one axis spanning the seam.
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  const std::vector<ChannelAxis> axes = detectChannelAxesTiled(g, src, 100, 40, 2);
  REQUIRE(!axes.empty());
  bool spans = false;
  for (const ChannelAxis &a : axes)
  {
    REQUIRE(a.points.size() == a.widthM.size());
    REQUIRE(a.points.size() == a.evidence.size());
    double lo = 1e9, hi = -1e9;
    for (const auto &p : a.points)
      if (std::abs(p[1] - 800.0) <= 20.0)
        lo = std::min(lo, p[0]), hi = std::max(hi, p[0]);
    spans = spans || (lo < 900.0 && hi > 1100.0);
  }
  CHECK(spans);
  // Worker count does not change the stitched output.
  const std::vector<ChannelAxis> one = detectChannelAxesTiled(g, src, 100, 40, 1);
  REQUIRE(one.size() == axes.size());
  for (std::size_t i = 0; i < axes.size(); ++i)
    CHECK(one[i].points == axes[i].points);
}

LL_TEST(channel_axes_golden_synthetic)
{
  std::string out;
  for (const bool channel : {true, false})
    for (const auto &[xEnd, xStart] : {std::pair{1500.0, -1e9}, std::pair{1200.0, 600.0}})
    {
      ChartSources src;
      const AnalysisGrid g = makeGrid(channel, xEnd, xStart, src);
      out += "== channel=" + std::to_string(channel) + " xEnd=" + std::to_string(xEnd) +
             " xStart=" + std::to_string(xStart) + "\n";
      out += serializeAxes(detectChannelAxes(g, src));
      out += "== tiled\n" + serializeAxes(detectChannelAxesTiled(g, src, 100, 40, 2));
    }
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  addBankContours(src);
  out += "== bank contours\n" + serializeAxes(detectChannelAxes(g, src));
  checkGolden("channel_axes_synthetic.txt", out);
}

LL_TEST(channel_axes_golden_real_enc)
{
  const leadline::SparseChart chart = leadline::readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
  const leadline::TinField tin = leadline::buildTinField(ct, in.depth);
  checkGolden("channel_axes_real_us5ny1cm.txt", serializeAxes(leadline::detectChartChannelAxes(tin, chart)));
}
