#include "interpolate/source_spacing.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "cdt.h"
#include "chart_quantizer.h"
#include "interpolate/strip_common.h"

namespace leadline
{

namespace
{

using Edge = std::array<int, 2>;

// Unique undirected edges of the triangulation, sorted (deterministic).
std::vector<Edge> uniqueEdges(const Triangulation &mesh)
{
  std::vector<Edge> out;
  out.reserve(3 * mesh.triangles.size());
  for (const Triangle &t : mesh.triangles)
  {
    for (const Edge &e : {Edge{t.a, t.b}, Edge{t.b, t.c}, Edge{t.c, t.a}})
    {
      out.push_back(e[0] < e[1] ? e : Edge{e[1], e[0]});
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

double medianOf(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  const auto mid = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), mid, v.end());
  return *mid;
}

std::vector<double> nodeMedians(const std::vector<Point> &nodes, const std::vector<Edge> &edges, const Quantizer &quant,
                                double fallbackM)
{
  std::vector<std::vector<double>> inc(nodes.size());
  for (const Edge &e : edges)
  {
    const Point &a = nodes[static_cast<std::size_t>(e[0])];
    const Point &b = nodes[static_cast<std::size_t>(e[1])];
    const double len = strip_detail::worldLen(quant, static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
    inc[static_cast<std::size_t>(e[0])].push_back(len);
    inc[static_cast<std::size_t>(e[1])].push_back(len);
  }
  std::vector<double> out(nodes.size(), fallbackM);
  for (std::size_t i = 0; i < nodes.size(); ++i)
  {
    if (!inc[i].empty())
    {
      out[i] = medianOf(inc[i]);
    }
  }
  return out;
}

} // namespace

SourceSpacing::SourceSpacing(const CdtInput &input, const Quantizer &quant)
    : input_(std::make_unique<CdtInput>(input)), medianLinkM_(strip_detail::medianLinkM(input, quant))
{
  if (input_->nodes.size() < 3)
  {
    nodeM_.assign(input_->nodes.size(), medianLinkM_);
    return;
  }
  const ConstrainedTriangulation ct = delaunayConstrained(input_->nodes, input_->constraints);
  edgeEnds_ = uniqueEdges(ct.mesh);
  nodeM_ = nodeMedians(input_->nodes, edgeEnds_, quant, medianLinkM_);
  std::vector<std::pair<Point, Point>> segs;
  segs.reserve(edgeEnds_.size());
  for (const Edge &e : edgeEnds_)
  {
    segs.emplace_back(input_->nodes[static_cast<std::size_t>(e[0])], input_->nodes[static_cast<std::size_t>(e[1])]);
  }
  edges_.build(segs);
}

double SourceSpacing::atM(const Point &p) const
{
  std::array<double, 2> hit{};
  std::size_t id = 0;
  if (edges_.empty() || !edges_.nearestWithId({static_cast<double>(p.x), static_cast<double>(p.y)}, hit, id))
  {
    return medianLinkM_;
  }
  const Edge &e = edgeEnds_[id];
  const Point &a = input_->nodes[static_cast<std::size_t>(e[0])];
  const Point &b = input_->nodes[static_cast<std::size_t>(e[1])];
  const double dx = static_cast<double>(b.x - a.x);
  const double dy = static_cast<double>(b.y - a.y);
  const double len2 = dx * dx + dy * dy;
  const double t = len2 > 0.0 ? std::clamp(((hit[0] - a.x) * dx + (hit[1] - a.y) * dy) / len2, 0.0, 1.0) : 0.0;
  return (1.0 - t) * nodeM_[static_cast<std::size_t>(e[0])] + t * nodeM_[static_cast<std::size_t>(e[1])];
}

SourceSpacing::~SourceSpacing() = default;

const CdtInput &scaleInput(const SparseChart &chart, const CdtInput &in)
{
  return chart.sourceSpacing ? chart.sourceSpacing->input() : in;
}

std::shared_ptr<const SourceSpacing> buildSourceSpacing(const SparseChart &chart)
{
  if (chart.sourceSpacing)
  {
    return chart.sourceSpacing; // already frozen upstream: never re-measure a chart that was changed
  }
  return std::make_shared<const SourceSpacing>(cdtInputFromChart(chart), quantizerFromChart(chart));
}

} // namespace leadline
