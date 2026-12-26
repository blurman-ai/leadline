// #174: product `leadline report` on an analytic truth-backed chart plus the real ENC fixture.
// Hard invariant columns must be zero, the truth guard must produce finite numbers, and two runs
// must write byte-identical metrics.csv / metrics.md.

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "chart_writer.h"
#include "cli/report.h"
#include "densify.h"
#include "evidence_class.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "stage4_mesh.h"
#include "test_harness.h"
#include "test_scratch.h"
#include "truth_field.h"

namespace
{

const std::string kRealChart = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

std::vector<std::string> split(const std::string &line)
{
  std::vector<std::string> out;
  std::string field;
  for (const char c : line)
  {
    if (c == ',')
    {
      out.push_back(field);
      field.clear();
    }
    else
    {
      field.push_back(c);
    }
  }
  out.push_back(field);
  return out;
}

std::map<std::string, std::string> rowOf(const std::string &csv, const std::string &needle)
{
  std::istringstream in(csv);
  std::string line;
  std::getline(in, line);
  const std::vector<std::string> header = split(line);
  while (std::getline(in, line))
  {
    if (line.rfind(needle, 0) == std::string::npos)
      continue;
    const std::vector<std::string> values = split(line);
    std::map<std::string, std::string> row;
    for (std::size_t i = 0; i < header.size() && i < values.size(); ++i)
      row[header[i]] = values[i];
    return row;
  }
  return {};
}

void checkHardInvariants(const std::map<std::string, std::string> &row)
{
  CHECK(row.at("originals_moved_x") == "0.0000");
  CHECK(row.at("originals_moved_y") == "0.0000");
  CHECK(row.at("originals_moved_z") == "0.0000");
  CHECK(row.at("dangling_interior_ends") == "0");
  CHECK(row.at("isobath_on_land") == "0");
}

void checkTruthGuard(const std::map<std::string, std::string> &row)
{
  CHECK(std::stod(row.at("truth_n")) > 0.0);
  for (const char *key : {"truth_rmse_naive", "truth_rmse_product", "truth_mae_naive", "truth_mae_product",
                          "truth_max_abs_naive", "truth_max_abs_product"})
    CHECK(std::isfinite(std::stod(row.at(key))));
  CHECK(std::isfinite(std::stod(row.at("truth_rmse_reduction_pct"))));
}

} // namespace

LL_TEST(report_cli_metrics_deterministic_and_invariants_zero)
{
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  const leadline::Stage4Mesh mesh = leadline::buildStage4Mesh(truth, 3125.0);
  const std::string chartPath = lltest::scratchPath("report_analytic.chart");
  leadline::writeChart(mesh.chart, chartPath);
  const std::string truthPath = lltest::scratchPath("report_truth.grid");
  truth.writeText(truthPath);

  leadline::cli::ReportOptions options;
  options.truthGrid = truthPath;
  const std::vector<std::string> charts = {chartPath, kRealChart};
  const std::string dirA = lltest::scratchDir("report_a");
  const std::string dirB = lltest::scratchDir("report_b");
  REQUIRE(leadline::cli::runReport(charts, dirA, options) == 0);
  REQUIRE(leadline::cli::runReport(charts, dirB, options) == 0);

  const std::string csv = slurp(dirA + "/metrics.csv");
  const std::string md = slurp(dirA + "/metrics.md");
  CHECK(csv == slurp(dirB + "/metrics.csv"));
  CHECK(md == slurp(dirB + "/metrics.md"));
  CHECK(md.find("Advisory reconstruction layer for simulation and appraisal") != std::string::npos);
  CHECK(csv.find("nan") == std::string::npos);

  const std::map<std::string, std::string> analytic = rowOf(csv, "report_analytic.chart");
  REQUIRE(!analytic.empty());
  checkHardInvariants(analytic);
  checkTruthGuard(analytic);
  CHECK(std::stod(analytic.at("mean_confidence")) > 0.0);
  CHECK(std::stod(analytic.at("mean_confidence")) <= 1.0);

  const std::map<std::string, std::string> real = rowOf(csv, "enc_us5ny1cm_sub.chart");
  REQUIRE(!real.empty());
  checkHardInvariants(real);
  // The low share is the share of the assumed class (#257), not of the numbers under some cut.
  const leadline::SurfaceBuild built =
      leadline::buildSurface(leadline::readChart(kRealChart), leadline::surface::kDefaultSurfaceMethod, {});
  double assumed = 0.0;
  double all = 0.0;
  for (const leadline::IsoLevel &level : built.isobaths)
  {
    for (const leadline::IsoSeg &seg : level.segs)
    {
      assumed += seg.evidence == leadline::EvidenceClass::Assumed ? 1.0 : 0.0;
      all += 1.0;
    }
  }
  CHECK(std::abs(std::stod(real.at("low_confidence_share")) - assumed / all) < 1e-3);
}
