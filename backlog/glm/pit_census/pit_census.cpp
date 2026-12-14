// Pit/overdeep census (backlog/glm/pit_census): the unmeasured half of the flat-floor rule —
// "no pit deeper than the chart evidence allows". For one chart and one registry surface:
//   (a) inserted-node local minima over the 1-ring, split by enclosure evidence (closed ring /
//       deeper-or-equal soundings / neither) — naive is the near-zero control;
//   (b) overdeep-vs-holdout at the paired fine chart's sounding positions (positive excess =
//       surface deeper than measured seabed), clustered and ranked (the truth-bearing axis);
//   (c) overdeep-vs-strip: lattice samples deeper than the Hörmann strip-proportional read between
//       the bracketing chart contours, threshold calibrated by the naive excess distribution of the
//       SAME chart, classified by enclosure evidence (suspect open slope vs evidence-enclosed);
//   (d) rung-sitting diagnostic: samples flat at a ladder rung while the strip read is away,
//       split into strip-justified / with a charted sounding nearby / unexplained.
// Python plots rows (plot_clusters.py); all geometry lives here.
//
// Input: --chart P [--truth T]... (repeatable, each a paired fine chart with GEOREF).
// Optional: --surface naive|canonical|strip|tension (default canonical), --step M (lattice, m),
//   --top K, --snd-range-m R (enclosure radius, default 2.4× median sounding spacing),
//   --holdout-min-excess E (default 10 m), --cluster-cell M (default 250 m),
//   --records PREFIX (per-truth-sounding rows, one file per truth chart),
//   --strip-rows PATH (overdeep lattice rows), --profile PATH (rows), --profile-center X Y,
//   --profile-len M (default 2000).
//
// Build (same pattern as flat_floor_census.cpp):
//   c++ -std=c++20 -O2 -I src pit_census.cpp build/release/libleadline_lab.a
//     build/release/libleadline_product.a -o build/release/pit_census
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "dcel_ops.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "quantizer.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chartPath;
  std::vector<std::string> truthPaths;
  std::string surface = "canonical";
  double step = 25.0;
  int top = 8;
  double sndRangeM = -1.0; // <0: 2.4 x median sounding spacing
  double holdoutMinExcess = 10.0;
  double clusterCell = 250.0;
  std::string recordsPrefix;
  std::string stripRowsPath;
  std::string profilePath;
  double profileCenterX = 0.0;
  double profileCenterY = 0.0;
  bool profileCenterGiven = false;
  double profileLen = 2000.0;
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    auto next = [&]() { return std::string(argv[++i]); };
    if (s == "--chart")
      a.chartPath = next();
    else if (s == "--truth")
      a.truthPaths.push_back(next());
    else if (s == "--surface")
      a.surface = next();
    else if (s == "--step")
      a.step = std::atof(argv[++i]);
    else if (s == "--top")
      a.top = std::atoi(argv[++i]);
    else if (s == "--snd-range-m")
      a.sndRangeM = std::atof(argv[++i]);
    else if (s == "--holdout-min-excess")
      a.holdoutMinExcess = std::atof(argv[++i]);
    else if (s == "--cluster-cell")
      a.clusterCell = std::atof(argv[++i]);
    else if (s == "--records")
      a.recordsPrefix = next();
    else if (s == "--strip-rows")
      a.stripRowsPath = next();
    else if (s == "--profile")
      a.profilePath = next();
    else if (s == "--profile-center")
    {
      a.profileCenterX = std::atof(argv[++i]);
      a.profileCenterY = std::atof(argv[++i]);
      a.profileCenterGiven = true;
    }
    else if (s == "--profile-len")
      a.profileLen = std::atof(argv[++i]);
    else
    {
      std::fprintf(stderr, "pit_census: unknown arg %s\n", s.c_str());
      std::exit(2);
    }
  }
  if (a.chartPath.empty())
  {
    std::fprintf(stderr, "usage: pit_census --chart P [--truth T]... [--surface S] [--step M] [--top K] "
                         "[--snd-range-m R] [--holdout-min-excess E] [--cluster-cell M] [--records PREFIX] "
                         "[--strip-rows P] [--profile P] [--profile-center X Y] [--profile-len M]\n");
    std::exit(2);
  }
  return a;
}

surface::SurfaceMethod parseSurface(const std::string &name)
{
  if (name == "naive")
    return surface::SurfaceMethod::Naive;
  if (name == "canonical")
    return surface::SurfaceMethod::Canonical;
  if (name == "strip")
    return surface::SurfaceMethod::Strip;
  if (name == "tension")
    return surface::SurfaceMethod::Tension;
  std::fprintf(stderr, "pit_census: unknown surface %s\n", name.c_str());
  std::exit(2);
}

struct Georef
{
  double lon0 = 0.0;
  double lat0 = 0.0;
  double mx = 0.0;
  double my = 0.0;
};

// First chart line only: "... GEOREF lon0=<int> lat0=<int> mx=<g> my=<g>" (readChart ignores it).
bool readGeoref(const std::string &path, Georef &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
    return false;
  const std::size_t pos = line.find("GEOREF");
  if (pos == std::string::npos)
    return false;
  return std::sscanf(line.c_str() + pos, "GEOREF lon0=%lf lat0=%lf mx=%lf my=%lf", &g.lon0, &g.lat0, &g.mx, &g.my) == 4;
}

struct Affine
{
  double sx = 1.0;
  double tx = 0.0;
  double sy = 1.0;
  double ty = 0.0;
};

// Truth world (metres, truth frame) -> coarse world (metres, coarse frame), per axis; lon0/lat0 are
// S-57 integer degrees (deg * 1e7). Same mapping crossband_bench uses, so record values replicate.
Affine truthToCoarse(const Georef &c, const Georef &t)
{
  Affine a;
  a.sx = c.mx / t.mx;
  a.tx = (t.lon0 - c.lon0) * 1e-7 * c.mx;
  a.sy = c.my / t.my;
  a.ty = (t.lat0 - c.lat0) * 1e-7 * c.my;
  return a;
}

// Even-odd point-in-ring test, world-metre doubles: a census classification, not a product
// predicate (ring vertices are integer grid; the 0.01 m level tolerance dwarfs double noise).
bool ringContains(const std::vector<Point> &ring, const Quantizer &quant, double wx, double wy)
{
  bool inside = false;
  const std::size_t n = ring.size();
  for (std::size_t i = 0, j = n - 1; i < n; j = i++)
  {
    const double ax = quant.toWorldX(ring[j].x), ay = quant.toWorldY(ring[j].y);
    const double bx = quant.toWorldX(ring[i].x), by = quant.toWorldY(ring[i].y);
    if ((ay > wy) != (by > wy) && wx < ax + (wy - ay) / (by - ay) * (bx - ax))
      inside = !inside;
  }
  return inside;
}

// Enclosure evidence of a claimed depth z at world point (wx, wy): the deepest closed chart ring
// with level <= z - 0.01 m containing the point (a charted depression bounds deeper water inside),
// and the distance to the nearest charted sounding at least as deep within range (-1 = none).
struct Enclosure
{
  double ringLevel = -1.0; // <0: no enclosing ring at/below the claimed depth
  double deepSndDist = -1.0;
};

Enclosure classifyEnclosure(const std::vector<std::pair<double, std::vector<Point>>> &rings,
                            const strip_detail::SoundingGrid &grid, const Quantizer &quant, double wx, double wy,
                            double z, double rangeM)
{
  Enclosure e;
  for (const auto &[level, ring] : rings)
  {
    if (level > z - 0.01 || !ringContains(ring, quant, wx, wy))
      continue;
    e.ringLevel = level; // rings visited shallow->deep; keep the deepest enclosing one
  }
  std::vector<strip_detail::SoundingEntry> near;
  grid.collectWithin(quant.toGrid(wx, wy), rangeM, near);
  for (const strip_detail::SoundingEntry &s : near)
    if (s.depth >= z - 1e-6)
    {
      const double d = std::hypot(quant.toWorldX(s.pos.x) - wx, quant.toWorldY(s.pos.y) - wy);
      if (e.deepSndDist < 0 || d < e.deepSndDist)
        e.deepSndDist = d;
    }
  return e;
}

const char *enclosureClass(const Enclosure &e)
{
  if (e.ringLevel >= 0)
    return "ring";
  return e.deepSndDist >= 0 ? "snd" : "neither";
}

// 8-connected components of rows bucketed on a square grid of `cell` metres (deterministic
// std::map order); all rows of a cell join, and a cell joins the component of its 8 neighbours.
// Rows with excess < minExcess are not bucketed at all (pass 0 for all-rows censuses).
template <typename Row>
void clusterComponents(const std::vector<Row> &rows, double cell, double minExcess,
                       std::vector<std::vector<std::size_t>> &out)
{
  std::map<std::pair<long, long>, std::vector<std::size_t>> cellOf;
  for (std::size_t i = 0; i < rows.size(); ++i)
  {
    if (rows[i].excess < minExcess)
      continue;
    cellOf[{static_cast<long>(std::lround(rows[i].x / cell)), static_cast<long>(std::lround(rows[i].y / cell))}]
        .push_back(i);
  }
  std::map<std::pair<long, long>, int> compOf;
  for (const auto &[cellKey, members] : cellOf)
  {
    if (compOf.count(cellKey))
      continue;
    std::vector<std::pair<long, long>> stack{cellKey};
    std::vector<std::size_t> comp(members.begin(), members.end());
    compOf[cellKey] = static_cast<int>(out.size());
    while (!stack.empty())
    {
      const auto [cx, cy] = stack.back();
      stack.pop_back();
      for (long dx = -1; dx <= 1; ++dx)
        for (long dy = -1; dy <= 1; ++dy)
        {
          const auto it = cellOf.find({cx + dx, cy + dy});
          if (it != cellOf.end() && !compOf.count(it->first))
          {
            compOf[it->first] = static_cast<int>(out.size());
            stack.push_back(it->first);
            comp.insert(comp.end(), it->second.begin(), it->second.end());
          }
        }
    }
    out.push_back(comp);
  }
}

// Worst-first cluster ranking: max excess desc, then size desc (the worst-case canon).
template <typename Row> void rankClusters(const std::vector<Row> &rows, std::vector<std::vector<std::size_t>> &clusters)
{
  const auto worstOf = [&](const std::vector<std::size_t> &c)
  {
    std::size_t w = c.front();
    for (const std::size_t i : c)
      if (rows[i].excess > rows[w].excess)
        w = i;
    return w;
  };
  std::sort(clusters.begin(), clusters.end(),
            [&](const auto &a, const auto &b)
            {
              const std::size_t wa = worstOf(a), wb = worstOf(b);
              return rows[wa].excess != rows[wb].excess ? rows[wa].excess > rows[wb].excess : a.size() > b.size();
            });
}

template <typename Row>
void reportClusters(const char *tag, const std::vector<std::vector<std::size_t>> &clusters,
                    const std::vector<Row> &rows, int top)
{
  std::printf("%sS n=%zu\n", tag, clusters.size());
  for (int k = 0; k < static_cast<int>(std::min<std::size_t>(top, clusters.size())); ++k)
  {
    const auto &c = clusters[k];
    double bx0 = 1e18, by0 = 1e18, bx1 = -1e18, by1 = -1e18, worst = -1e18, sum = 0;
    int nRing = 0, nSnd = 0, nNeither = 0;
    std::size_t worstIdx = c.front();
    for (const std::size_t i : c)
    {
      bx0 = std::min(bx0, rows[i].x);
      by0 = std::min(by0, rows[i].y);
      bx1 = std::max(bx1, rows[i].x);
      by1 = std::max(by1, rows[i].y);
      sum += rows[i].excess;
      if (rows[i].excess > worst)
        worstIdx = i, worst = rows[i].excess;
      const Enclosure e{rows[i].ringLevel, rows[i].deepSndDist};
      const char *cls = enclosureClass(e);
      if (cls[0] == 'r')
        ++nRing;
      else if (cls[0] == 's')
        ++nSnd;
      else
        ++nNeither;
    }
    std::printf("%s rank=%d n=%zu worst=%.2f mean=%.2f bbox=%.0f,%.0f..%.0f,%.0f worstAt=%.0f,%.0f z=%.2f "
                "lin=%.2f truth=%.1f ring=%d snd=%d neither=%d\n",
                tag, k, c.size(), worst, sum / static_cast<double>(c.size()), bx0, by0, bx1, by1, rows[worstIdx].x,
                rows[worstIdx].y, rows[worstIdx].z, rows[worstIdx].lin, rows[worstIdx].truth, nRing, nSnd, nNeither);
  }
}

// Adjacency of mesh vertices (1-ring) over every non-wall half-edge: a quay/cliff severs depth
// continuity, so the vertex across a wall is not a depth neighbourhood of this side.
std::vector<std::vector<int>> ringAdjacency(const Dcel &dcel)
{
  std::vector<std::vector<int>> adj(dcel.vertices.size());
  for (std::size_t he = 0; he < dcel.halfEdges.size(); ++he)
  {
    if (dcel.halfEdges[he].wall)
      continue;
    adj[static_cast<std::size_t>(dcel.halfEdges[he].origin)].push_back(halfEdgeDest(dcel, static_cast<int>(he)));
  }
  return adj;
}

struct Quantiles
{
  double p50 = 0, p90 = 0, p99 = 0, max = 0, min = 0;
};

Quantiles quantilesOf(std::vector<double> v)
{
  Quantiles q;
  if (v.empty())
    return q;
  std::sort(v.begin(), v.end());
  q.min = v.front();
  q.max = v.back();
  q.p50 = v[v.size() / 2];
  q.p90 = v[static_cast<std::size_t>(0.90 * static_cast<double>(v.size()))];
  q.p99 = v[static_cast<std::size_t>(0.99 * static_cast<double>(v.size()))];
  return q;
}

// One lattice position's surface-independent strip read (pass 0), so every surface's excess is
// z(p) - lin(p) over the identical water lattice.
struct StripRead
{
  double lin = 0.0;
  bool ok = false;
};

struct OverRow
{
  double x = 0, y = 0, z = 0, lin = 0, excess = 0, truth = 0, ringLevel = -1, deepSndDist = -1;
};

struct QuantArgs
{
  const Quantizer *quant;
  const Dcel *dcel;
  const std::vector<bool> *landMask;
  double step;
  double x0, y0, x1, y1;
};

} // namespace

int main(int argc, char **argv)
{
  const Args args = parseArgs(argc, argv);
  const surface::SurfaceMethod method = parseSurface(args.surface);

  SparseChart chart = readChart(args.chartPath);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);

  SurfaceParams params;
  SurfaceBuild b = buildSurface(chart, method, params);
  std::printf("BUILD surface=%s detail=%s\n", args.surface.c_str(), b.detail.c_str());
  Dcel dcel = buildDcel(b.tin.ct);
  const std::vector<bool> landMask = landFaceMask(b.tin, chart);
  const std::vector<std::vector<int>> ringAdj = ringAdjacency(dcel);

  // Sounding proximity grid + closed rings per level (shallow->deep) for enclosure classification.
  const double medianSpacing = strip_detail::medianSoundingSpacingM(chart.soundings, quant);
  const double rangeM = args.sndRangeM > 0 ? args.sndRangeM : (medianSpacing > 0 ? 2.4 * medianSpacing : 500.0);
  const strip_detail::SoundingGrid sndGrid(chart.soundings, quant, rangeM);
  std::vector<std::pair<double, std::vector<Point>>> rings;
  {
    const ContourGraph cg = buildContourGraph(chart);
    for (const ContourLine &l : cg.lines)
      if (l.closed && l.pts.size() >= 3)
        rings.emplace_back(l.level, l.pts);
    std::sort(rings.begin(), rings.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
  }

  // ---- (a) inserted-node local minima ------------------------------------------- //
  {
    const std::map<std::pair<std::int64_t, std::int64_t>, int> vidx = vertexIndex(dcel);
    std::vector<int> insertedIdx;
    int unmatched = 0;
    for (std::size_t i = static_cast<std::size_t>(b.originalNodeCount); i < b.input.nodes.size(); ++i)
    {
      const auto it = vidx.find({b.input.nodes[i].x, b.input.nodes[i].y});
      if (it != vidx.end())
        insertedIdx.push_back(it->second);
      else
        ++unmatched;
    }
    struct MinRow
    {
      double x, y, z, ringLevel, deepSndDist, ringDrop;
      std::uint8_t evid;
    };
    int minima = 0, nRing = 0, nSnd = 0, nNeither = 0;
    std::map<int, int> evidHist;
    std::vector<MinRow> rows;
    for (const int v : insertedIdx)
    {
      const double z = b.tin.depth[static_cast<std::size_t>(v)];
      double shallowestNbr = 0;
      bool have = false;
      for (const int u : ringAdj[static_cast<std::size_t>(v)])
      {
        const double zu = b.tin.depth[static_cast<std::size_t>(u)];
        shallowestNbr = have ? std::min(shallowestNbr, zu) : zu;
        have = true;
      }
      if (!have || z > shallowestNbr - 1e-6)
        continue; // strict local minimum: below EVERY 1-ring neighbour
      ++minima;
      const double wx = quant.toWorldX(dcel.vertices[static_cast<std::size_t>(v)].x);
      const double wy = quant.toWorldY(dcel.vertices[static_cast<std::size_t>(v)].y);
      const Enclosure e = classifyEnclosure(rings, sndGrid, quant, wx, wy, z, rangeM);
      const char *cls = enclosureClass(e);
      if (cls[0] == 'r')
        ++nRing;
      else if (cls[0] == 's')
        ++nSnd;
      else
        ++nNeither;
      const int bits = b.heightEvidence.empty() ? 0 : b.heightEvidence[static_cast<std::size_t>(v)];
      ++evidHist[bits];
      rows.push_back({wx, wy, z, e.ringLevel, e.deepSndDist, z - shallowestNbr, static_cast<std::uint8_t>(bits)});
    }
    std::sort(rows.begin(), rows.end(), [](const MinRow &a, const MinRow &b) { return a.z > b.z; });
    std::printf("MINIMA surface=%s inserted=%zu unmatched=%d minima=%d ring=%d snd=%d neither=%d "
                "sndRangeM=%.1f ringsClosed=%zu\n",
                args.surface.c_str(), insertedIdx.size(), unmatched, minima, nRing, nSnd, nNeither, rangeM,
                rings.size());
    for (const auto &[bits, n] : evidHist)
      std::printf("MINEVID bits=%d n=%d\n", bits, n);
    for (int k = 0; k < static_cast<int>(std::min<std::size_t>(args.top, rows.size())); ++k)
      std::printf("MIN rank=%d x=%.1f y=%.1f z=%.2f drop=%.2f ringLevel=%.1f deepSndDist=%.1f evid=%u\n", k, rows[k].x,
                  rows[k].y, rows[k].z, rows[k].ringDrop, rows[k].ringLevel, rows[k].deepSndDist, rows[k].evid);
  }

  // ---- (c) strip census: pass 0 = surface-independent strip reads on the water lattice ---------- //
  // Strip bracket selection is the project's own hormannAtDepth convention: the rung pair
  // bracketing the NAIVE P1 read at the point (a reference depth, not the measured surface). A
  // purely geometric nearest-rung pick would fabricate reads in contour-free deep plains — the
  // nearest charted contours there can be shallow shelf rungs tens of km away (GR4APP12: a
  // 1660 m plain whose nearest rung pair read ~10 m). Outside the ladder span (datum/headroom
  // side, deeper than the deepest rung) the strip read does not exist: mark, don't fabricate.
  const LevelLines ll = buildLevelLines(chart);
  SurfaceBuild nb = buildSurface(chart, surface::SurfaceMethod::Naive, params);
  Dcel nd = buildDcel(nb.tin.ct);
  double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
  for (const Point &v : dcel.vertices)
  {
    x0 = std::min(x0, quant.toWorldX(v.x));
    x1 = std::max(x1, quant.toWorldX(v.x));
    y0 = std::min(y0, quant.toWorldY(v.y));
    y1 = std::max(y1, quant.toWorldY(v.y));
  }
  std::vector<StripRead> strip;
  std::vector<double> naiveExcess;
  long lattice = 0, maskedLand = 0, noStrip = 0, noP1 = 0;
  for (double y = y0 + args.step; y < y1; y += args.step)
    for (double x = x0 + args.step; x < x1; x += args.step)
    {
      const Point g = quant.toGrid(x, y);
      const int face = locateFace(dcel, g, 0);
      if (face < 0)
        continue;
      if (landMask[static_cast<std::size_t>(face)])
      {
        ++maskedLand;
        continue;
      }
      const std::optional<double> zn = sampleDepth(nb.tin, nd, g, 0);
      StripRead s;
      if (!zn.has_value())
      {
        ++noP1;
        strip.push_back(s);
        ++lattice;
        continue;
      }
      const int pair = rungPairAt(ll, *zn);
      if (pair < 0)
      {
        ++noStrip;
        strip.push_back(s);
        ++lattice;
        continue;
      }
      const HormannSample h =
          hormannAt(ll, {static_cast<double>(g.x), static_cast<double>(g.y)}, ll.levels[static_cast<std::size_t>(pair)],
                    ll.levels[static_cast<std::size_t>(pair) + 1]);
      s.ok = h.ok;
      s.lin = h.lin;
      strip.push_back(s);
      if (h.ok)
        naiveExcess.push_back(*zn - h.lin);
      ++lattice;
    }
  std::printf("STRIPLATTICE lattice=%ld maskedLand=%ld noStrip=%ld noP1=%ld step=%.0f\n", lattice, maskedLand, noStrip,
              noP1, args.step);

  // Naive null distribution calibrates the overdeep threshold on THIS chart (naive cannot
  // manufacture depth beyond charted evidence; its p99 excess is the honest floor).
  const Quantiles nq = quantilesOf(naiveExcess);
  const double threshold = nq.p99;
  std::printf("STRIPCAL naive n=%zu p50=%.2f p90=%.2f p99=%.2f max=%.2f -> threshold=%.2f\n", naiveExcess.size(),
              nq.p50, nq.p90, nq.p99, nq.max, threshold);

  // ---- pass 1: target excess + overdeep rows + rung-sitting diagnostic in one walk --------------- //
  std::vector<double> excess;
  excess.reserve(strip.size());
  std::vector<OverRow> overRows;
  long sits = 0, sitsJustified = 0, sitsNearSnd = 0;
  {
    std::size_t k = 0;
    for (double y = y0 + args.step; y < y1; y += args.step)
      for (double x = x0 + args.step; x < x1; x += args.step)
      {
        const Point g = quant.toGrid(x, y);
        const int face = locateFace(dcel, g, 0);
        const bool member = face >= 0 && !landMask[static_cast<std::size_t>(face)];
        if (member)
        {
          const std::optional<double> z = sampleDepth(b.tin, dcel, g, 0);
          const StripRead &s = strip[k];
          if (z.has_value() && s.ok)
          {
            excess.push_back(*z - s.lin);
            double rung = 0;
            int rungIdx = -1;
            for (std::size_t li = 0; li < ll.levels.size(); ++li)
              if (std::fabs(*z - ll.levels[li]) <= 0.15)
              {
                rung = ll.levels[li];
                rungIdx = static_cast<int>(li);
                break;
              }
            // Away from that rung's own geometry: a sample within 2 lattice steps of the contour
            // trivially reads the rung level (originals are pinned there) — not a flat-floor fact.
            bool atRung = false;
            if (rungIdx >= 0)
            {
              std::array<double, 2> rq{};
              if (ll.nearestOnRung(rungIdx, {static_cast<double>(g.x), static_cast<double>(g.y)}, rq))
                atRung = strip_detail::worldLen(quant, rq[0] - static_cast<double>(g.x),
                                                rq[1] - static_cast<double>(g.y)) > 2 * args.step;
            }
            if (atRung)
            {
              ++sits;
              if (std::fabs(s.lin - rung) <= 1.0)
                ++sitsJustified;
              else
              {
                std::vector<strip_detail::SoundingEntry> near;
                sndGrid.collectWithin(g, 100.0, near);
                if (!near.empty())
                  ++sitsNearSnd;
              }
            }
            if (*z - s.lin > threshold)
            {
              const Enclosure e = classifyEnclosure(rings, sndGrid, quant, x, y, *z, rangeM);
              overRows.push_back({x, y, *z, s.lin, *z - s.lin, 0.0, e.ringLevel, e.deepSndDist});
            }
          }
          ++k; // strip[] holds one entry per MEMBER point; non-members must not consume an index
        }
      }
  }
  const Quantiles q = quantilesOf(excess);
  long over = 0;
  for (const double e : excess)
    if (e > threshold)
      ++over;
  std::printf("STRIP surface=%s n=%zu p50=%.2f p90=%.2f p99=%.2f max=%.2f overThreshold=%ld\n", args.surface.c_str(),
              excess.size(), q.p50, q.p90, q.p99, q.max, over);
  std::printf("RUNGSIT sits=%ld stripJustified=%ld nearSounding=%ld unexplained=%ld\n", sits, sitsJustified,
              sitsNearSnd, sits - sitsJustified - sitsNearSnd);

  FILE *srows = args.stripRowsPath.empty() ? nullptr : std::fopen(args.stripRowsPath.c_str(), "w");
  if (srows)
    std::fprintf(srows, "x,y,z,lin,excess,ringLevel,deepSndDist\n");
  for (const OverRow &r : overRows)
    if (srows)
      std::fprintf(srows, "%.1f,%.1f,%.3f,%.3f,%.3f,%.1f,%.1f\n", r.x, r.y, r.z, r.lin, r.excess, r.ringLevel,
                   r.deepSndDist);
  if (srows)
    std::fclose(srows);

  // 8-connected clusters of overdeep samples on the step lattice, ranked by worst excess.
  std::vector<std::vector<std::size_t>> clusters;
  clusterComponents(overRows, args.step, threshold, clusters);
  rankClusters(overRows, clusters);
  reportClusters("SCLUSTER", clusters, overRows, args.top);

  // ---- (b) overdeep-vs-holdout at paired fine-chart sounding positions -------------------------- //
  for (std::size_t ti = 0; ti < args.truthPaths.size(); ++ti)
  {
    const std::string &tp = args.truthPaths[ti];
    const std::string base = tp.substr(tp.find_last_of('/') + 1);
    Georef cg, tg;
    if (!readGeoref(args.chartPath, cg) || !readGeoref(tp, tg))
    {
      std::fprintf(stderr, "pit_census: missing GEOREF on %s or %s — skip holdout\n", args.chartPath.c_str(),
                   tp.c_str());
      continue;
    }
    SparseChart truth = readChart(tp);
    const Affine aff = truthToCoarse(cg, tg);
    FILE *rec =
        args.recordsPrefix.empty() ? nullptr : std::fopen((args.recordsPrefix + "." + base + ".tsv").c_str(), "w");
    if (rec)
      std::fprintf(rec, "wx,wy,truth,z,excess,lin,ringLevel,deepSndDist\n");
    struct HoldRow
    {
      double x, y, truth, z, excess, lin = 0, ringLevel, deepSndDist;
    };
    std::vector<HoldRow> hold;
    int inHull = 0;
    double sumAbs = 0;
    for (const Sounding &s : truth.soundings)
    {
      const double wx = aff.sx * static_cast<double>(s.pos.x) / truth.scaleX + aff.tx;
      const double wy = aff.sy * static_cast<double>(s.pos.y) / truth.scaleY + aff.ty;
      const Point g = quant.toGrid(wx, wy);
      const std::optional<double> z = sampleDepth(b.tin, dcel, g, 0);
      if (!z.has_value())
        continue;
      ++inHull;
      const Enclosure e = classifyEnclosure(rings, sndGrid, quant, wx, wy, *z, rangeM);
      // Same strip convention as the lattice: bracket rungs by the naive P1 read at the point.
      double lin = 0;
      const std::optional<double> zn = sampleDepth(nb.tin, nd, g, 0);
      if (zn.has_value())
      {
        const int pair = rungPairAt(ll, *zn);
        if (pair >= 0)
        {
          const HormannSample h =
              hormannAt(ll, {static_cast<double>(g.x), static_cast<double>(g.y)},
                        ll.levels[static_cast<std::size_t>(pair)], ll.levels[static_cast<std::size_t>(pair) + 1]);
          if (h.ok)
            lin = h.lin;
        }
      }
      hold.push_back({wx, wy, s.depth, *z, *z - s.depth, lin, e.ringLevel, e.deepSndDist});
      sumAbs += std::fabs(*z - s.depth);
      if (rec)
        std::fprintf(rec, "%.3f,%.3f,%.2f,%.3f,%.3f,%.3f,%.1f,%.1f\n", wx, wy, s.depth, *z, *z - s.depth, lin,
                     e.ringLevel, e.deepSndDist);
    }
    if (rec)
      std::fclose(rec);
    std::vector<double> ex;
    ex.reserve(hold.size());
    for (const HoldRow &r : hold)
      ex.push_back(r.excess);
    const Quantiles hq = quantilesOf(ex);
    long over10 = 0, over20 = 0, under10 = 0;
    for (const HoldRow &r : hold)
    {
      over10 += r.excess > 10;
      over20 += r.excess > 20;
      under10 += r.excess < -10;
    }
    std::printf("HOLDOUT truth=%s surface=%s n=%d inHull=%d meanAbs=%.2f p99=%.2f max=%.2f min=%.2f over10=%ld "
                "over20=%ld under10=%ld\n",
                base.c_str(), args.surface.c_str(), static_cast<int>(hold.size()), inHull,
                hold.empty() ? 0.0 : sumAbs / static_cast<double>(hold.size()), hq.p99, hq.max, hq.min, over10, over20,
                under10);
    std::vector<std::vector<std::size_t>> hc;
    clusterComponents(hold, args.clusterCell, args.holdoutMinExcess, hc);
    rankClusters(hold, hc);
    reportClusters("XCLUSTER", hc, hold, args.top);
  }

  // ---- profile through the requested centre (world metres, coarse frame) ------------------------ //
  if (!args.profilePath.empty())
  {
    const double cx = args.profileCenterGiven ? args.profileCenterX : (x0 + x1) / 2;
    const double cy = args.profileCenterGiven ? args.profileCenterY : (y0 + y1) / 2;
    // Direction: toward the deeper rung of the centre's naive bracket (local downslope), so the
    // section crosses the local isobath strike; fall back to the deepest rung outside the ladder.
    std::array<double, 2> dir{1.0, 0.0};
    const std::array<double, 2> pg{static_cast<double>(quant.toGrid(cx, cy).x),
                                   static_cast<double>(quant.toGrid(cx, cy).y)};
    std::array<double, 2> q{};
    int downRung = static_cast<int>(ll.levels.size()) - 1;
    const std::optional<double> zn = sampleDepth(nb.tin, nd, quant.toGrid(cx, cy), 0);
    if (zn.has_value())
    {
      const int pair = rungPairAt(ll, *zn);
      if (pair >= 0)
        downRung = pair + 1;
    }
    if (ll.nearestOnRung(downRung, pg, q))
    {
      const double wxd = (q[0] - pg[0]) / quant.scaleX(), wyd = (q[1] - pg[1]) / quant.scaleY();
      const double d = std::hypot(wxd, wyd);
      if (d > 0)
        dir = {wxd / d, wyd / d}; // world-metre unit vector
    }
    FILE *pf = std::fopen(args.profilePath.c_str(), "w");
    if (pf)
    {
      std::fprintf(pf, "t,wx,wy,z\n");
      constexpr int kSamples = 201;
      for (int i = 0; i < kSamples; ++i)
      {
        const double t = -args.profileLen / 2 + args.profileLen * static_cast<double>(i) / (kSamples - 1);
        const double wx = cx + dir[0] * t, wy = cy + dir[1] * t;
        const Point g = quant.toGrid(wx, wy);
        const std::optional<double> z = sampleDepth(b.tin, dcel, g, 0);
        std::fprintf(pf, "%.1f,%.2f,%.2f,%.3f\n", t, wx, wy, z.has_value() ? *z : -1.0);
      }
      std::fclose(pf);
      std::printf("PROFILE center=%.1f,%.1f dir=%.4f,%.4f len=%.0f path=%s\n", cx, cy, dir[0], dir[1], args.profileLen,
                  args.profilePath.c_str());
    }
  }

  std::printf("DONE chart=%s surface=%s\n", args.chartPath.c_str(), args.surface.c_str());
  return 0;
}
