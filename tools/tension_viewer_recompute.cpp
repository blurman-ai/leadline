#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "export/tension_recompute.h"

namespace
{

bool parseJsonStringAfter(const std::string &json, const std::string &key, std::string &out)
{
  const std::size_t pos = json.find("\"" + key + "\"");
  if (pos == std::string::npos)
    return false;
  const std::size_t colon = json.find(':', pos + key.size() + 2);
  if (colon == std::string::npos)
    return false;
  const std::size_t q1 = json.find('"', colon + 1);
  if (q1 == std::string::npos)
    return false;
  const std::size_t q2 = json.find('"', q1 + 1);
  if (q2 == std::string::npos)
    return false;
  out = json.substr(q1 + 1, q2 - q1 - 1);
  return true;
}

bool parseJsonNumberAfter(const std::string &json, const std::string &key, double &out)
{
  const std::size_t pos = json.find("\"" + key + "\"");
  if (pos == std::string::npos)
    return false;
  const std::size_t colon = json.find(':', pos + key.size() + 2);
  if (colon == std::string::npos)
    return false;
  char *end = nullptr;
  const double v = std::strtod(json.c_str() + colon + 1, &end);
  if (end == json.c_str() + colon + 1)
    return false;
  out = v;
  return true;
}

bool parseJsonBoolAfter(const std::string &json, const std::string &key, bool &out)
{
  const std::size_t pos = json.find("\"" + key + "\"");
  if (pos == std::string::npos)
    return false;
  const std::size_t colon = json.find(':', pos + key.size() + 2);
  if (colon == std::string::npos)
    return false;
  const std::size_t start = json.find_first_not_of(" \t\r\n", colon + 1);
  if (start == std::string::npos)
    return false;
  if (json.compare(start, 4, "true") == 0)
  {
    out = true;
    return true;
  }
  if (json.compare(start, 5, "false") == 0)
  {
    out = false;
    return true;
  }
  return false;
}

bool parseCropString(const std::string &s, std::array<double, 4> &crop)
{
  std::stringstream ss(s);
  char c1 = 0, c2 = 0, c3 = 0;
  return static_cast<bool>(ss >> crop[0] >> c1 >> crop[1] >> c2 >> crop[2] >> c3 >> crop[3]) && c1 == ',' &&
         c2 == ',' && c3 == ',';
}

leadline::TensionRecomputeRequest parseJsonRequest(const std::string &line)
{
  leadline::TensionRecomputeRequest req;
  parseJsonStringAfter(line, "preset", req.preset);
  parseJsonStringAfter(line, "chart", req.chartPath);
  parseJsonNumberAfter(line, "holdout", req.holdoutLevel);
  std::string cropText;
  if (parseJsonStringAfter(line, "crop", cropText) && !parseCropString(cropText, req.crop.emplace()))
    throw std::runtime_error("invalid crop string");
  parseJsonNumberAfter(line, "depthPower", req.params.depthPower);
  parseJsonBoolAfter(line, "adaptiveDepthPower", req.params.adaptiveDepthPower);
  parseJsonNumberAfter(line, "fcNormalWeight", req.params.fcNormalWeight);
  parseJsonBoolAfter(line, "navierContours", req.params.navierContours);
  parseJsonNumberAfter(line, "anisoGain", req.params.anisoGain);
  parseJsonNumberAfter(line, "planCurvGain", req.params.planCurvGain);
  parseJsonNumberAfter(line, "tensionScale", req.params.tensionScale);
  parseJsonNumberAfter(line, "bankWeight", req.params.bankWeight);
  parseJsonNumberAfter(line, "thalwegWeight", req.params.thalwegWeight);
  parseJsonNumberAfter(line, "densityFactor", req.params.densityFactor);
  parseJsonNumberAfter(line, "minSpacingM", req.params.minSpacingM);
  parseJsonNumberAfter(line, "maxSpacingM", req.params.maxSpacingM);
  double intParam = 0.0;
  if (parseJsonNumberAfter(line, "maxFreeNodes", intParam))
    req.params.maxFreeNodes = static_cast<int>(intParam);
  if (parseJsonNumberAfter(line, "odtIters", intParam))
    req.params.odtIters = static_cast<int>(intParam);
  return req;
}

bool parseBoolFlag(const std::string &arg, leadline::TensionRecomputeRequest &req)
{
  if (arg == "--tension-adaptive-power")
    req.params.adaptiveDepthPower = true;
  else if (arg == "--no-tension-adaptive-power")
    req.params.adaptiveDepthPower = false;
  else if (arg == "--tension-navier-contours")
    req.params.navierContours = true;
  else if (arg == "--no-tension-navier-contours")
    req.params.navierContours = false;
  else
    return false;
  return true;
}

bool parseDoubleParamFlag(const std::string &arg, const std::string &val, leadline::TensionSurfaceParams &p)
{
  const std::pair<const char *, double *> table[] = {
      {"--tension-power", &p.depthPower},      {"--tension-fc-normal", &p.fcNormalWeight},
      {"--tension-aniso", &p.anisoGain},       {"--tension-curv-gain", &p.planCurvGain},
      {"--tension-scale", &p.tensionScale},    {"--tension-bank", &p.bankWeight},
      {"--tension-thalweg", &p.thalwegWeight},
  };
  for (const auto &entry : table)
  {
    if (arg == entry.first)
    {
      *entry.second = std::atof(val.c_str());
      return true;
    }
  }
  return false;
}

bool parseValueFlag(int &i, int argc, char **argv, leadline::TensionRecomputeRequest &req, std::string &outPath)
{
  if (i + 1 >= argc)
    return false;
  const std::string arg = argv[i];
  const std::string val = argv[++i];
  if (parseDoubleParamFlag(arg, val, req.params))
    return true;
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
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (!parseBoolFlag(arg, req) && !parseValueFlag(i, argc, argv, req, outPath))
    {
      std::cerr << "tension_viewer_recompute: unknown or invalid argument: " << arg << '\n';
      return 2;
    }
  }
  if (req.preset.empty() && req.chartPath.empty())
    req.preset = "gr3cfqqk_rc22";
  leadline::TensionRecomputeSession session;
  writeOutput(session.recompute(req), outPath);
  return 0;
}
