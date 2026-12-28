#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "densify.h"
#include "params/provenance.h"
#include "routing/passability_types.h"

namespace leadline::params
{

enum class ParamType : std::uint8_t
{
  Double,
  Int,
  Bool
};

enum class ParamGroup : std::uint8_t
{
  Densify,
  Scheduler,
  Tension,
  Route // read by `leadline route` only; no part of SurfaceParams
};

// One generation knob. Ranges are validation limits; the optional ui_* fields are the narrower,
// interactive-control range. Defaults are not duplicated here: they are read from the parameter
// structs themselves through `offset`, so the C++ struct remains the single default-bearing source.
struct ParamSpec
{
  std::string_view key;
  std::string_view cli;
  std::string_view cliOff;
  std::string_view unit;
  std::string_view meaning;
  std::string_view citation;
  std::string_view uiGroup;
  ParamType type;
  ParamGroup group;
  std::size_t offset;
  double minValue;
  double maxValue;
  bool uiVisible;
  double uiMinValue;
  double uiMaxValue;
  double uiStep;
  int uiDecimals;
};

[[nodiscard]] const std::vector<ParamSpec> &schema();
// #309: numeric controls of `leadline route`, kept apart because they are not parameters of the surface.
[[nodiscard]] const std::vector<ParamSpec> &routeSchema();
[[nodiscard]] bool routeParamsInRange(const routing::PassabilityParams &params);
[[nodiscard]] const ParamSpec *findParam(ParamGroup group, std::string_view key);
[[nodiscard]] const ParamSpec *findCliParam(const std::string &flag, bool &negated);
[[nodiscard]] std::string_view groupName(ParamGroup group);
[[nodiscard]] std::string_view typeName(ParamType type);
[[nodiscard]] std::string_view gitDescribe();

struct CliParamResult
{
  bool matched = false;
  bool ok = true;
  bool consumedValue = false;
  std::string error;
};

// Applies one `--flag [value]` through the schema. Numeric flags consume `value`; boolean flags accept
// an optional on/off (true/false/1/0) word after the flag and otherwise do not consume it. Negative
// boolean spellings are `--no-<flag>`, plus explicit legacy aliases in the table.
[[nodiscard]] CliParamResult applySurfaceCliParam(SurfaceParams &params, const std::string &flag,
                                                  const std::string *value);

// Applies one scalar value addressed by its canonical schema key. Returns false with `error` set for
// unknown keys, malformed numbers, non-integral ints, non-finite values, and range violations.
[[nodiscard]] bool applyParamText(SurfaceParams &params, ParamGroup group, std::string_view key, std::string_view text,
                                  std::string &error);

enum class JsonKind : std::uint8_t
{
  Null,
  Bool,
  Number,
  String,
  Object,
  Array
};

// Small JSON value model used at CLI/worker boundaries. It is serialization input only; no geometry
// or pipeline logic depends on it.
struct JsonValue
{
  JsonKind kind = JsonKind::Null;
  bool boolean = false;
  double number = 0.0;
  std::string string;
  std::map<std::string, JsonValue> object;
  std::vector<JsonValue> array;
};

[[nodiscard]] JsonValue parseJson(std::string_view text);

// Applies every member of a JSON object to one schema group. Unknown keys and type/range violations
// throw std::invalid_argument; absent keys keep their current values.
void applyParamsJson(SurfaceParams &params, ParamGroup group, const JsonValue &object);

void writeSchemaJson(std::ostream &out);

[[nodiscard]] std::string canonicalParamsJson(const DensifyParams &params);
[[nodiscard]] std::string canonicalParamsJson(const SchedulerParams &params);
[[nodiscard]] std::string canonicalParamsJson(const TensionSurfaceParams &params);
[[nodiscard]] std::string canonicalSurfaceParamsJson(surface::SurfaceMethod method, const SurfaceParams &params);
[[nodiscard]] std::string canonicalSurfaceParamsHash(surface::SurfaceMethod method, const SurfaceParams &params);
[[nodiscard]] std::uint64_t stableHash64(std::string_view text);
[[nodiscard]] OutputProvenance makeOutputProvenance(surface::SurfaceMethod method, const SurfaceParams &params);

} // namespace leadline::params
