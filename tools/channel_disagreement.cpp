// #289: where the two channel detectors of the classification stage disagree on one chart.
// usage: channel_disagreement <chart>
// SUM: supported axis length, the part of it outside all channel pairs, runs (A), channels of pairs, those without axis
// A: a run of a supported axis outside every channel pair, longer than its mean width: middle x y, length, width
// B: a channel of pairs that no supported axis enters: mean x y of its ring, length, width, level. All in world metres.

#include <array>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

#include "chart_quantizer.h"
#include "chart_reader.h"
#include "geomorph/chart_forms.h"
#include "stage4.h"

using namespace leadline;

namespace
{

using World = std::array<double, 2>;

struct ChannelRing
{
  int channel = -1;
  std::vector<World> at;
};

struct Tally
{
  double axes = 0.0;
  double outside = 0.0;
  int runs = 0;
  std::vector<char> entered; // by channel
};

struct Run
{
  std::size_t from = 0;
  std::size_t steps = 0;
  double length = 0.0;
  double widths = 0.0;
};

bool inside(const std::vector<World> &r, const World &p)
{
  bool in = false;
  for (std::size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
  {
    if ((r[i][1] > p[1]) != (r[j][1] > p[1]) &&
        p[0] < (r[j][0] - r[i][0]) * (p[1] - r[i][1]) / (r[j][1] - r[i][1]) + r[i][0])
    {
      in = !in;
    }
  }
  return in;
}

std::vector<ChannelRing> ringsOf(const std::vector<IsobathPair> &pairs, const Quantizer &q)
{
  std::vector<ChannelRing> out;
  for (const IsobathPair &pair : pairs)
  {
    if (pair.channel < 0)
    {
      continue;
    }
    out.push_back({pair.channel, {}});
    for (const Point &p : pair.ring)
    {
      out.back().at.push_back({q.toWorldX(p.x), q.toWorldY(p.y)});
    }
  }
  return out;
}

bool enter(const std::vector<ChannelRing> &rings, const World &p, Tally &tally)
{
  bool in = false;
  for (const ChannelRing &ring : rings)
  {
    if (inside(ring.at, p))
    {
      in = true;
      tally.entered[static_cast<std::size_t>(ring.channel)] = 1;
    }
  }
  return in;
}

void closeRun(const channels::ChannelAxis &axis, Run &run, Tally &tally)
{
  const double width = run.steps > 0 ? run.widths / static_cast<double>(run.steps) : 0.0;
  if (run.steps > 0 && run.length > width)
  {
    const World &mid = axis.points[run.from + run.steps / 2];
    std::printf("A %.0f %.0f %.0f %.0f\n", mid[0], mid[1], run.length, width);
    tally.outside += run.length;
    ++tally.runs;
  }
  run = {};
}

void followAxis(const channels::ChannelAxis &axis, const std::vector<ChannelRing> &rings, Tally &tally)
{
  Run run;
  for (std::size_t k = 1; k < axis.points.size(); ++k)
  {
    const World &a = axis.points[k - 1], &b = axis.points[k];
    const bool supported = axis.evidence[k - 1].status == channels::SectionStatus::Supported &&
                           axis.evidence[k].status == channels::SectionStatus::Supported;
    const double step = std::hypot(b[0] - a[0], b[1] - a[1]);
    tally.axes += supported ? step : 0.0;
    if (!supported || enter(rings, {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2}, tally))
    {
      closeRun(axis, run, tally);
      continue;
    }
    run.from = run.steps == 0 ? k - 1 : run.from;
    ++run.steps;
    run.length += step;
    run.widths += axis.widthM[k];
  }
  closeRun(axis, run, tally);
}

void printMissed(const std::vector<IsobathPair> &pairs, const Quantizer &q, Tally &tally)
{
  int channels = 0, missed = 0;
  for (std::size_t i = 0; i < pairs.size(); ++i)
  {
    if (pairs[i].channel != static_cast<int>(i))
    {
      continue;
    }
    ++channels;
    if (tally.entered[i] != 0)
    {
      continue;
    }
    ++missed;
    World mean{0.0, 0.0};
    for (const Point &p : pairs[i].ring)
    {
      mean[0] += q.toWorldX(p.x) / static_cast<double>(pairs[i].ring.size());
      mean[1] += q.toWorldY(p.y) / static_cast<double>(pairs[i].ring.size());
    }
    std::printf("B %.0f %.0f %.0f %.0f %g\n", mean[0], mean[1], pairs[i].lengthM, pairs[i].meanWidthM, pairs[i].level);
  }
  std::printf("SUM axes_km %.1f outside_km %.1f A %d channels %d B %d\n", tally.axes / 1e3, tally.outside / 1e3,
              tally.runs, channels, missed);
}

void run(const std::string &path)
{
  const SparseChart chart = readChart(path);
  const ChartForms forms = classifyChart(buildMeshFromChart(chart).tin, chart);
  const Quantizer q = quantizerFromChart(chart);
  const std::vector<ChannelRing> rings = ringsOf(forms.channels, q);
  Tally tally;
  tally.entered.assign(forms.channels.size(), 0);
  for (const channels::ChannelAxis &axis : forms.axes)
  {
    followAxis(axis, rings, tally);
  }
  printMissed(forms.channels, q, tally);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc != 2)
  {
    std::fprintf(stderr, "usage: channel_disagreement <chart>\n");
    return 2;
  }
  try
  {
    run(argv[1]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "channel_disagreement: %s\n", e.what());
    return 1;
  }
  return 0;
}
