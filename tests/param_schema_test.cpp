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
  // #200 added three off-by-default scheduler fields (localRelax=false), #203 one more
  // (localRelaxTension=0.0) and #204 two more (needGain=0, flatSoundingTension=0): the canonical surface
  // those hashes name is unchanged, only the declared parameter set grew. #210 removed the dead
  // `profileWarpWeight` tension row, and #213 added two off-by-default tension fields
  // (tensionScaleField=false, tensionFieldC=0.07), so both hashes below changed with the declared
  // parameter set only. #212 added one off-by-default tension field (bracketDeviation=false), so both
  // hashes moved again with the declared parameter set alone. #215 added two off-by-default scheduler
  // fields (localRelaxBiharmonic=false, localRelaxChartBracket=false), and #216 added one more
  // (localRelaxQp=false), moving the canonical hash only. #231 added one off-by-default densify field
  // (curvedSourceIsobaths=false), moving both hashes with the declared parameter set alone, and one
  // off-by-default scheduler field (localSourceScale=false), moving the canonical hash only.
  // #228 added four off-by-default scheduler fields (placementLaw=0, placementAngleDeg=140,
  // placementAspect=4, placementGrade=0.5), and one off-by-default post-loop height field
  // (postLoopHeightSolve=false), moving the canonical hash only. #232 added three off-by-default
  // scheduler lab fields (slopeWeight=2, slopeTargetMode=0, postLoopOdtIters=0), then one more
  // (correctionLoopMode=0), moving the canonical hash only each time. #229 added one off-by-default
  // densify field (c1ExactHaloDepth=0), moving both hashes with the declared parameter set alone.
  CHECK(canonicalHash == "65cb8cd6ec45701e");
  CHECK(leadline::SchedulerParams{}.budget == 4096);  // #191 allocation budget, not a surface-default flip
  CHECK(leadline::SchedulerParams{}.profileSpanning); // dean-strip evidence is part of canonical topology
  CHECK(tensionHash == "6775124b38238a40");
  // #227 added emptyPocketFlat (tension) and slopeCorridorCap (scheduler), both off by default.
  CHECK(canonicalHash ==
        leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params));

  const leadline::OutputProvenance provenance =
      leadline::params::makeOutputProvenance(leadline::surface::SurfaceMethod::Canonical, params);
  CHECK(provenance.method == "canonical");
  CHECK(provenance.paramsHash == canonicalHash);
  CHECK(!provenance.gitDescribe.empty());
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
  params.tension.referenceFromOriginals = !params.tension.referenceFromOriginals;
  CHECK(base != leadline::params::canonicalSurfaceParamsHash(leadline::surface::SurfaceMethod::Canonical, params));
}

LL_TEST(param_schema_tension_amle_survives_and_dead_profile_warp_row_is_gone)
{
  leadline::SurfaceParams params;
  const std::string amleText = "20";
  const leadline::params::CliParamResult amle =
      leadline::params::applySurfaceCliParam(params, "--tension-amle", &amleText);
  CHECK(amle.matched);
  CHECK(amle.ok);
  CHECK(amle.consumedValue);
  CHECK(params.tension.amleIters == 20);

  const leadline::params::CliParamResult removed =
      leadline::params::applySurfaceCliParam(params, "--tension-profile-warp-weight", &amleText);
  CHECK(!removed.matched);
  CHECK(leadline::params::findParam(leadline::params::ParamGroup::Tension, "profileWarpWeight") == nullptr);
  CHECK(leadline::params::findParam(leadline::params::ParamGroup::Tension, "amleIters") != nullptr);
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

  // #213: boolean flags accept an optional on/off word; the field coefficient is a schema double.
  const std::string onText = "on";
  const leadline::params::CliParamResult fieldOn =
      leadline::params::applySurfaceCliParam(params, "--tension-scale-field", &onText);
  CHECK(fieldOn.matched && fieldOn.ok && fieldOn.consumedValue);
  CHECK(params.tension.tensionScaleField);
  const std::string offText = "off";
  const leadline::params::CliParamResult fieldOff =
      leadline::params::applySurfaceCliParam(params, "--tension-scale-field", &offText);
  CHECK(fieldOff.matched && fieldOff.ok && fieldOff.consumedValue);
  CHECK(!params.tension.tensionScaleField);
  const std::string cText = "0.09";
  const leadline::params::CliParamResult fieldC =
      leadline::params::applySurfaceCliParam(params, "--tension-field-c", &cText);
  CHECK(fieldC.matched && fieldC.ok && fieldC.consumedValue);
  CHECK(params.tension.tensionFieldC == 0.09);

  // #212: the bracket-deviation bound is an opt-in boolean flag.
  const std::string bdOnText = "on";
  const leadline::params::CliParamResult bdOn =
      leadline::params::applySurfaceCliParam(params, "--tension-bracket-deviation", &bdOnText);
  CHECK(bdOn.matched && bdOn.ok && bdOn.consumedValue);
  CHECK(params.tension.bracketDeviation);
  const leadline::params::CliParamResult bdOff =
      leadline::params::applySurfaceCliParam(params, "--no-tension-bracket-deviation", nullptr);
  CHECK(bdOff.matched && bdOff.ok);
  CHECK(!params.tension.bracketDeviation);

  // #216: local QP relaxer is an opt-in boolean scheduler flag.
  const leadline::params::CliParamResult qpOn =
      leadline::params::applySurfaceCliParam(params, "--sched-local-relax-qp", &onText);
  CHECK(qpOn.matched && qpOn.ok && qpOn.consumedValue);
  CHECK(params.scheduler.localRelaxQp);
  const leadline::params::CliParamResult postOn =
      leadline::params::applySurfaceCliParam(params, "--sched-post-loop-height", &onText);
  CHECK(postOn.matched && postOn.ok && postOn.consumedValue);
  CHECK(params.scheduler.postLoopHeightSolve);

  // #232 lab sensitivity flags.
  const std::string swText = "0";
  const leadline::params::CliParamResult sw =
      leadline::params::applySurfaceCliParam(params, "--sched-slope-weight", &swText);
  CHECK(sw.matched && sw.ok && sw.consumedValue && params.scheduler.slopeWeight == 0.0);
  const std::string stText = "2";
  const leadline::params::CliParamResult st =
      leadline::params::applySurfaceCliParam(params, "--sched-slope-target-mode", &stText);
  CHECK(st.matched && st.ok && st.consumedValue && params.scheduler.slopeTargetMode == 2);
  const std::string odText = "1";
  const leadline::params::CliParamResult od =
      leadline::params::applySurfaceCliParam(params, "--sched-post-loop-odt-iters", &odText);
  CHECK(od.matched && od.ok && od.consumedValue && params.scheduler.postLoopOdtIters == 1);
  const std::string clText = "2";
  const leadline::params::CliParamResult cl =
      leadline::params::applySurfaceCliParam(params, "--sched-correction-loop", &clText);
  CHECK(cl.matched && cl.ok && cl.consumedValue && params.scheduler.correctionLoopMode == 2);
  const std::string clRestrictedText = "3";
  const leadline::params::CliParamResult clRestricted =
      leadline::params::applySurfaceCliParam(params, "--sched-correction-loop", &clRestrictedText);
  CHECK(clRestricted.matched && clRestricted.ok && clRestricted.consumedValue &&
        params.scheduler.correctionLoopMode == 3);

  // #229 plateau fix: opt-in one-ring C1 exact-level contour halo (0 default, 1 max).
  const std::string haloOnText = "1";
  const leadline::params::CliParamResult haloOn =
      leadline::params::applySurfaceCliParam(params, "--c1-exact-halo", &haloOnText);
  CHECK(haloOn.matched && haloOn.ok && haloOn.consumedValue && params.densify.c1ExactHaloDepth == 1);
  const std::string haloOffText = "0";
  const leadline::params::CliParamResult haloOff =
      leadline::params::applySurfaceCliParam(params, "--c1-exact-halo", &haloOffText);
  CHECK(haloOff.matched && haloOff.ok && haloOff.consumedValue && params.densify.c1ExactHaloDepth == 0);
  const std::string haloBadText = "2";
  const leadline::params::CliParamResult haloBad =
      leadline::params::applySurfaceCliParam(params, "--c1-exact-halo", &haloBadText);
  CHECK(haloBad.matched && !haloBad.ok && params.densify.c1ExactHaloDepth == 0);
  const std::string clText3 = "4";
  const leadline::params::CliParamResult cl3 =
      leadline::params::applySurfaceCliParam(params, "--sched-correction-loop", &clText3);
  CHECK(cl3.matched && cl3.ok && cl3.consumedValue && params.scheduler.correctionLoopMode == 4);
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
