// #289 tool: the test of spikes at soundings on the product surface.
//
// Reads one or more sparse charts, builds the product surface with the default parameters
// through the public API (buildSurface), measures every sounding and prints the per-sounding
// list (value, limit, class, judged or not) and totals per class. No detector is called, so
// every sounding has class "unknown" here; library callers may pass classes explicitly.
//
// usage: sounding_spikes <chart> [<chart> ...]
#include "validate/sounding_spikes.h"

#include <cstdio>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "densify.h"

using namespace leadline;

namespace
{

void printOptional(bool present, double value)
{
  if (present)
  {
    std::printf("%.6f", value);
  }
  else
  {
    std::printf("NA");
  }
}

void printRecord(const SoundingSpikeRecord &r)
{
  const bool valueKnown = r.reason != SoundingSpikeReason::LeavesWater && r.reason != SoundingSpikeReason::NotOnSurface;
  std::printf("SOUNDING index=%d x=%lld y=%lld depth=%.3f class=%s judged=%s standing_out=%s value=", r.soundingIndex,
              static_cast<long long>(r.pos.x), static_cast<long long>(r.pos.y), r.chartDepth,
              soundingSpikeClassName(r.soundingClass), r.judged ? "yes" : "no", r.standingOut ? "yes" : "no");
  printOptional(valueKnown, r.value);
  std::printf(" limit=");
  printOptional(r.hasLimit, r.limit);
  std::printf(" r=%.3f slope=%.6f controls=%d reason=%s\n", r.localSpacingM, r.localSlope, r.controlCount,
              soundingSpikeReasonName(r.reason));
}

void printTotals(const SoundingSpikeResult &result)
{
  for (const SoundingSpikeClassTotal &t : result.totals)
  {
    std::printf("TOTAL class=%s soundings=%d judged=%d standing_out=%d not_judged=%d excess_median=%.6f "
                "excess_p90=%.6f excess_max=%.6f excess_sum=%.6f\n",
                soundingSpikeClassName(t.soundingClass), t.soundings, t.judged, t.standingOut, t.notJudged,
                t.excessMedian, t.excessP90, t.excessMax, t.excessSum);
  }
  std::printf("SUMMARY soundings=%zu judged=%d standing_out=%d not_judged=%zu control_nodes=%d\n",
              result.records.size(), result.judged, result.standingOut,
              result.records.size() - static_cast<std::size_t>(result.judged), result.controlNodes);
}

void runChart(const std::string &path)
{
  const SparseChart chart = readChart(path);
  const SurfaceBuild surface = buildSurface(chart, surface::kDefaultSurfaceMethod, SurfaceParams{});
  const SoundingSpikeResult result = measureSoundingSpikes(surface.tin, chart);
  std::printf("# chart=%s surface=%s\n", path.c_str(), surfaceMethodInfo(surface::kDefaultSurfaceMethod).name);
  for (const SoundingSpikeRecord &r : result.records)
  {
    printRecord(r);
  }
  printTotals(result);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sounding_spikes <chart> [<chart> ...]\n");
    return 2;
  }
  for (int i = 1; i < argc; ++i)
  {
    runChart(argv[i]);
  }
  return 0;
}
