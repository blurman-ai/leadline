#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "export/tension_recompute.h"
#include "params/param_schema.h"

namespace
{

bool parseCropString(const std::string &s, std::array<double, 4> &crop);

bool applyRecomputeKey(leadline::TensionRecomputeRequest &req, const std::string &key,
                       const leadline::params::JsonValue &v)
{
  using leadline::params::JsonKind;
  if (key == "preset")
  {
    if (v.kind != JsonKind::String)
      throw std::invalid_argument("preset must be a string");
    req.preset = v.string;
    return true;
  }
  if (key == "chart")
  {
    if (v.kind != JsonKind::String)
      throw std::invalid_argument("chart must be a string");
    req.chartPath = v.string;
    return true;
  }
  if (key == "holdout")
  {
    if (v.kind != JsonKind::Number)
      throw std::invalid_argument("holdout must be a number");
    req.holdoutLevel = v.number;
    return true;
  }
  if (key == "crop")
  {
    if (v.kind != JsonKind::String || !parseCropString(v.string, req.crop.emplace()))
      throw std::invalid_argument("invalid crop string");
    return true;
  }
  return false;
}

leadline::TensionRecomputeRequest parseJsonRequest(const std::string &line)
{
  using leadline::params::JsonKind;
  const leadline::params::JsonValue root = leadline::params::parseJson(line);
  if (root.kind != JsonKind::Object)
    throw std::invalid_argument("recompute request must be a JSON object");
  leadline::TensionRecomputeRequest req;
  leadline::params::JsonValue tension;
  tension.kind = JsonKind::Object;
  for (const auto &entry : root.object)
  {
    if (applyRecomputeKey(req, entry.first, entry.second))
      continue;
    if (entry.first == "params")
    {
      if (entry.second.kind != JsonKind::Object)
        throw std::invalid_argument("params must be a JSON object");
      for (const auto &param : entry.second.object)
        tension.object.emplace(param.first, param.second);
      continue;
    }
    if (leadline::params::findParam(leadline::params::ParamGroup::Tension, entry.first) == nullptr)
      throw std::invalid_argument("unknown recompute parameter: " + entry.first);
    tension.object.emplace(entry.first, entry.second);
  }
  leadline::SurfaceParams surface;
  leadline::params::applyParamsJson(surface, leadline::params::ParamGroup::Tension, tension);
  req.params = surface.tension;
  return req;
}

bool parseCropString(const std::string &s, std::array<double, 4> &crop)
{
  std::stringstream ss(s);
  char c1 = 0, c2 = 0, c3 = 0;
  return static_cast<bool>(ss >> crop[0] >> c1 >> crop[1] >> c2 >> crop[2] >> c3 >> crop[3]) && c1 == ',' &&
         c2 == ',' && c3 == ',';
}

bool parseSchemaFlag(int &i, int argc, char **argv, leadline::SurfaceParams &params, std::string &error)
{
  bool negated = false;
  const leadline::params::ParamSpec *spec = leadline::params::findCliParam(argv[i], negated);
  if (spec == nullptr)
    return false;
  if (spec->group != leadline::params::ParamGroup::Tension)
  {
    error = std::string(argv[i]) + " is not a tension parameter";
    return true;
  }
  std::string nextValue;
  const std::string *next = nullptr;
  if (i + 1 < argc)
  {
    nextValue = argv[i + 1];
    next = &nextValue;
  }
  const leadline::params::CliParamResult r = leadline::params::applySurfaceCliParam(params, argv[i], next);
  if (r.consumedValue && next != nullptr)
    ++i;
  if (!r.ok)
    error = r.error;
  return true;
}

bool parseValueFlag(int &i, int argc, char **argv, leadline::TensionRecomputeRequest &req, std::string &outPath)
{
  if (i + 1 >= argc)
    return false;
  const std::string arg = argv[i];
  const std::string val = argv[++i];
  if (arg == "--preset")
    req.preset = val;
  else if (arg == "--chart")
    req.chartPath = val;
  else if (arg == "--holdout")
    req.holdoutLevel = std::atof(val.c_str());
  else if (arg == "--crop")
    return parseCropString(val, req.crop.emplace());
  else if (arg == "--out")
    outPath = val;
  else
    return false;
  return true;
}

int runWorker()
{
  leadline::TensionRecomputeSession session;
  std::string line;
  while (std::getline(std::cin, line))
  {
    if (line.empty())
      continue;
    try
    {
      const leadline::TensionRecomputeRequest req = parseJsonRequest(line);
      const leadline::RecomputeOutput out = session.recompute(req);
      leadline::writeRecomputeJson(out, std::cout);
      std::cout << '\n' << std::flush;
    }
    catch (const std::exception &e)
    {
      std::cout << "{\"error\":\"" << e.what() << "\"}\n" << std::flush;
    }
  }
  return 0;
}

bool parseRecomputeCli(int argc, char **argv, leadline::TensionRecomputeRequest &req, std::string &outPath)
{
  leadline::SurfaceParams surface;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    std::string schemaError;
    if (parseSchemaFlag(i, argc, argv, surface, schemaError))
    {
      if (!schemaError.empty())
      {
        std::cerr << "tension_viewer_recompute: " << schemaError << '\n';
        return false;
      }
      continue;
    }
    if (!parseValueFlag(i, argc, argv, req, outPath))
    {
      std::cerr << "tension_viewer_recompute: unknown or invalid argument: " << arg << '\n';
      return false;
    }
  }
  req.params = surface.tension;
  return true;
}

void writeOutput(const leadline::RecomputeOutput &out, const std::string &outPath)
{
  if (outPath.empty())
  {
    leadline::writeRecomputeJson(out, std::cout);
    std::cout << '\n';
    return;
  }
  std::ofstream ofs(outPath);
  leadline::writeRecomputeJson(out, ofs);
  ofs << '\n';
}

} // namespace

int main(int argc, char **argv)
{
  for (int i = 1; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--worker")
      return runWorker();
  }
  leadline::TensionRecomputeRequest req;
  std::string outPath;
  if (!parseRecomputeCli(argc, argv, req, outPath))
    return 2;
  if (req.preset.empty() && req.chartPath.empty())
    req.preset = "gr3cfqqk_rc22";
  leadline::TensionRecomputeSession session;
  writeOutput(session.recompute(req), outPath);
  return 0;
}
