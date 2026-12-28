#include <sstream>
#include <stdexcept>
#include <string>

#include "params/param_schema.h"
#include "test_harness.h"

namespace
{

leadline::params::JsonValue schemaDefaults(const leadline::params::JsonValue &schemaRoot, const char *groupName)
{
  using leadline::params::JsonKind;
  using leadline::params::JsonValue;
  JsonValue out;
  out.kind = JsonKind::Object;
  const JsonValue &groups = schemaRoot.object.at("groups");
  for (const JsonValue &spec : groups.object.at(groupName).array)
  {
    out.object.emplace(spec.object.at("key").string, spec.object.at("default"));
  }
  return out;
}

leadline::SurfaceParams defaultsFromSchemaJson(const std::string &schemaJson)
{
  using leadline::params::ParamGroup;
  const leadline::params::JsonValue root = leadline::params::parseJson(schemaJson);
  leadline::SurfaceParams params;
  leadline::params::applyParamsJson(params, ParamGroup::Densify, schemaDefaults(root, "densify"));
  leadline::params::applyParamsJson(params, ParamGroup::Scheduler, schemaDefaults(root, "scheduler"));
  leadline::params::applyParamsJson(params, ParamGroup::Tension, schemaDefaults(root, "tension"));
  return params;
}

} // namespace

LL_TEST(param_schema_round_trip_hash_is_stable)
{
  std::ostringstream schemaOut;
  leadline::params::writeSchemaJson(schemaOut);
  const leadline::SurfaceParams params = defaultsFromSchemaJson(schemaOut.str());
  const std::string canonicalHash =
      leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params);
  const std::string tensionHash =
      leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Tension, params);
  // #239 purged every opt-in row without an active owner from the schema: the canonical
  // parameter set now holds only the product parameters and the controls of the promoted
  // tension default, so both hashes changed with the declared parameter set alone.
  // #258 added channelBeds, on by default: both hashes changed again.
  // #267 added limitExtrema, on by default: and again.
  // #288 raised pcgIters default from 250 to 5000 so PCG solves to tolerance.
  // It then added cellsPerSpacing, formRefinement and curvedFacets, and tensionScale went from 2.5 to 2.0 and now
  // counts in spacings of the soundings and not in mesh edges.
  CHECK(canonicalHash == "ed5ae2c07d28a2c9");
  CHECK(leadline::SchedulerParams{}.budget == 4096);  // #191 allocation budget, not a surface-default flip
  CHECK(leadline::SchedulerParams{}.profileSpanning); // dean-strip evidence is part of canonical topology
  CHECK(tensionHash == "ad53f1065e583bd7");
  CHECK(canonicalHash ==
        leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params));

  const leadline::OutputProvenance provenance =
      leadline::params::makeOutputProvenance(leadline::surface::SurfaceMethod::Canonical, params);
  CHECK(provenance.method == "canonical");
  CHECK(provenance.paramsHash == canonicalHash);
  CHECK(!provenance.gitDescribe.empty());
}

LL_TEST(param_schema_names_the_route_controls_apart_from_the_surface)
{
  std::ostringstream out;
  leadline::params::writeSchemaJson(out);
  const leadline::params::JsonValue root = leadline::params::parseJson(out.str());
  CHECK(root.object.at("groups").object.count("route") == 0); // clients send every group as surface parameters
  const std::vector<leadline::params::JsonValue> &route = root.object.at("commands").object.at("route").array;
  REQUIRE(route.size() == 4);
  CHECK(route[3].object.at("cli").string == "--water-level");
  CHECK(route[3].object.at("default").number == 0.0);
  const std::vector<leadline::params::JsonValue> &inputs = root.object.at("command_inputs").object.at("route").array;
  REQUIRE(inputs.size() == 2);
  CHECK(inputs[0].object.at("cli").string == "--tide");
  CHECK(inputs[1].object.at("cli").string == "--chart-datum");
}

LL_TEST(canonical_params_hash_covers_tension_height_solve)
{
  // Canonical heights come from the tension solve (#191): a tension parameter must change its provenance.
  leadline::SurfaceParams params;
  const std::string base =
      leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params);
  params.tension.fcNormalWeight += 1.0;
  CHECK(base != leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params));
  params = leadline::SurfaceParams{};
  params.tension.tensionScale += 0.5;
  CHECK(base != leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params));
}

LL_TEST(param_schema_purged_rows_are_not_addressable)
{
  leadline::SurfaceParams params;
  const std::string text = "20";
  const leadline::params::CliParamResult amle = leadline::params::applySurfaceCliParam(params, "--tension-amle", &text);
  CHECK(!amle.matched);
  CHECK(leadline::params::findParam(leadline::params::ParamGroup::Tension, "amleIters") == nullptr);
  CHECK(leadline::params::findParam(leadline::params::ParamGroup::Tension, "thalwegWeight") == nullptr);
  CHECK(leadline::params::findParam(leadline::params::ParamGroup::Scheduler, "localRelaxQp") == nullptr);
}

LL_TEST(param_schema_rejects_unknown_malformed_and_out_of_range_values)
{
  leadline::SurfaceParams params;
  std::string error;
  CHECK(!leadline::params::applyParamText(params, leadline::params::ParamGroup::Tension, "notAKey", "1", error));
  CHECK(error.find("unknown") != std::string::npos);
  CHECK(!leadline::params::applyParamText(params, leadline::params::ParamGroup::Tension, "tensionScale", "101", error));
  CHECK(error.find("outside") != std::string::npos);
  CHECK(!leadline::params::applyParamText(params, leadline::params::ParamGroup::Tension, "pcgIters", "2.5", error));
  CHECK(error.find("malformed") != std::string::npos || error.find("integer") != std::string::npos);
}

LL_TEST(param_schema_cli_parser_consumes_values_and_negative_booleans)
{
  leadline::SurfaceParams params;
  const std::string scaleText = "3.25";
  const leadline::params::CliParamResult scale =
      leadline::params::applySurfaceCliParam(params, "--tension-scale", &scaleText);
  CHECK(scale.matched);
  CHECK(scale.ok);
  CHECK(scale.consumedValue);
  CHECK(params.tension.tensionScale == 3.25);

  const leadline::params::CliParamResult navier =
      leadline::params::applySurfaceCliParam(params, "--no-tension-navier-contours", nullptr);
  CHECK(navier.matched);
  CHECK(navier.ok);
  CHECK(!navier.consumedValue);
  CHECK(!params.tension.navierContours);

  const leadline::params::CliParamResult unknown = leadline::params::applySurfaceCliParam(params, "--unknown", nullptr);
  CHECK(!unknown.matched);

  // Boolean flags accept an optional on/off word (kept rows only).
  const std::string offText = "off";
  const leadline::params::CliParamResult clampOff =
      leadline::params::applySurfaceCliParam(params, "--tension-depare-clamp", &offText);
  CHECK(clampOff.matched && clampOff.ok && clampOff.consumedValue);
  CHECK(!params.tension.depareClamp);

  // #239: purged opt-in rows are no longer part of the product CLI.
  const std::string onText = "on";
  for (const char *flag : {"--tension-scale-field", "--sched-local-relax-qp", "--sched-slope-weight", "--tension-amle"})
  {
    const leadline::params::CliParamResult removed = leadline::params::applySurfaceCliParam(params, flag, &onText);
    CHECK(!removed.matched);
  }
}

LL_TEST(param_schema_iso_header_carries_method_hash_and_version)
{
  leadline::SparseChart chart;
  chart.scaleX = 100.0;
  chart.scaleY = 100.0;
  chart.originX = 1000.0;
  chart.originY = 2000.0;
  leadline::SurfaceParams params;
  const leadline::OutputProvenance provenance =
      leadline::params::makeOutputProvenance(leadline::surface::SurfaceMethod::Tension, params);
  std::ostringstream out;
  leadline::writeIso(out, {}, chart, &provenance);
  CHECK(out.str().find("ISO 100 1000 2000\n") == 0);
  CHECK(out.str().find("META method=tension params_hash=" + provenance.paramsHash +
                       " git_describe=" + provenance.gitDescribe + "\n") != std::string::npos);
}

LL_TEST(param_schema_json_parser_reads_nested_values_and_escapes)
{
  const leadline::params::JsonValue root = leadline::params::parseJson(
      R"({"num":-1.25e2,"yes":true,"no":false,"nothing":null,"text":"a\nb\u0041","arr":[1,{"x":"y"}],"empty":{}})");
  REQUIRE(root.kind == leadline::params::JsonKind::Object);
  CHECK(root.object.at("num").number == -125.0);
  CHECK(root.object.at("yes").boolean);
  CHECK(!root.object.at("no").boolean);
  CHECK(root.object.at("nothing").kind == leadline::params::JsonKind::Null);
  CHECK(root.object.at("text").string == std::string("a\nbA"));
  REQUIRE(root.object.at("arr").array.size() == 2);
  CHECK(root.object.at("arr").array[0].number == 1.0);
  CHECK(root.object.at("arr").array[1].object.at("x").string == "y");
  CHECK(root.object.at("empty").object.empty());
}

LL_TEST(param_schema_apply_params_json_typed_values_and_errors)
{
  leadline::SurfaceParams params;
  const leadline::params::JsonValue update =
      leadline::params::parseJson(R"({"tensionScale":3.5,"pcgIters":77,"navierContours":false})");
  leadline::params::applyParamsJson(params, leadline::params::ParamGroup::Tension, update);
  CHECK(params.tension.tensionScale == 3.5);
  CHECK(params.tension.pcgIters == 77);
  CHECK(!params.tension.navierContours);

  bool wrongType = false;
  try
  {
    leadline::params::applyParamsJson(params, leadline::params::ParamGroup::Tension,
                                      leadline::params::parseJson(R"({"tensionScale":"3.5"})"));
  }
  catch (const std::invalid_argument &)
  {
    wrongType = true;
  }
  CHECK(wrongType);

  bool unknown = false;
  try
  {
    leadline::params::applyParamsJson(params, leadline::params::ParamGroup::Tension,
                                      leadline::params::parseJson(R"({"mystery":1})"));
  }
  catch (const std::invalid_argument &)
  {
    unknown = true;
  }
  CHECK(unknown);
}
