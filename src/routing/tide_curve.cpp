#include "routing/tide_curve.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <sstream>
#include <stdexcept>

namespace leadline::routing
{
namespace
{

constexpr std::int64_t kDayS = 86400;

// Days since 1970-01-01 of a proleptic Gregorian date (H. Hinnant, chrono-compatible date algorithms, public domain).
std::int64_t daysFromCivil(std::int64_t y, int m, int d)
{
  y -= m <= 2 ? 1 : 0;
  const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
  const std::int64_t yoe = y - era * 400;
  const std::int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

[[noreturn]] void fail(const std::string &what) { throw std::invalid_argument("tide curve: " + what); }

std::string restOfLine(std::istringstream &line)
{
  std::string text;
  std::getline(line >> std::ws, text);
  while (!text.empty() && (text.back() == '\r' || text.back() == ' '))
    text.pop_back();
  return text;
}

TideKind parseKind(const std::string &text)
{
  if (text == "prediction")
    return TideKind::Prediction;
  if (text == "synthetic")
    return TideKind::Synthetic;
  fail("KIND is '" + text + "', expected prediction or synthetic");
}

std::string *headerField(const std::string &word, TideCurve &curve, std::string &kind)
{
  if (word == "KIND")
    return &kind;
  if (word == "STATION")
    return &curve.station;
  if (word == "SOURCE")
    return &curve.source;
  return word == "DATUM" ? &curve.datum : nullptr;
}

TideSample parseSample(const std::string &time, std::istringstream &line)
{
  TideSample out;
  out.utcS = parseUtc(time);
  std::string tail;
  if (!(line >> out.heightM) || !std::isfinite(out.heightM) || (line >> tail))
    fail("no single height after " + time);
  return out;
}

void appendSample(TideCurve &curve, const TideSample &s)
{
  if (!curve.samples.empty())
  {
    const std::int64_t step = s.utcS - curve.samples.back().utcS;
    if (step <= 0)
      fail("time does not increase at " + formatUtc(s.utcS));
    if (step > kLargestTideStepS)
      fail("more than an hour without a sample before " + formatUtc(s.utcS));
  }
  curve.samples.push_back(s);
}

} // namespace

const char *tideKindName(TideKind kind) { return kind == TideKind::Prediction ? "prediction" : "synthetic"; }

std::int64_t parseUtc(const std::string &text)
{
  int y = 0;
  int mo = 0;
  int d = 0;
  int h = 0;
  int mi = 0;
  int used = 0;
  const bool read = std::sscanf(text.c_str(), "%4d-%2d-%2dT%2d:%2dZ%n", &y, &mo, &d, &h, &mi, &used) == 5;
  if (!read || used != static_cast<int>(text.size()) || mo < 1 || mo > 12 || d < 1 || h < 0 || h > 23 || mi < 0 ||
      mi > 59)
    fail("time '" + text + "' is not YYYY-MM-DDThh:mmZ");
  const std::int64_t utcS = daysFromCivil(y, mo, d) * kDayS + h * 3600 + mi * 60;
  if (formatUtc(utcS) != text)
    fail("no such date: '" + text + "'");
  return utcS;
}

std::string formatUtc(std::int64_t utcS)
{
  const std::int64_t days = (utcS >= 0 ? utcS : utcS - kDayS + 1) / kDayS;
  const std::int64_t rest = utcS - days * kDayS;
  const std::int64_t z = days + 719468;
  const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const std::int64_t doe = z - era * 146097;
  const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const std::int64_t mp = (5 * doy + 2) / 153;
  const int day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  const int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  const int year = static_cast<int>(yoe + era * 400 + (month <= 2 ? 1 : 0));
  char out[64];
  std::snprintf(out, sizeof(out), "%04d-%02d-%02dT%02d:%02dZ", year, month, day, static_cast<int>(rest / 3600),
                static_cast<int>(rest % 3600 / 60));
  return out;
}

TideCurve readTideCurve(std::istream &in)
{
  TideCurve curve;
  std::string kind;
  std::string text;
  while (std::getline(in, text))
  {
    std::istringstream line(text);
    std::string word;
    if (!(line >> word) || word[0] == '#')
      continue;
    std::string *field = headerField(word, curve, kind);
    if (field != nullptr)
      *field = restOfLine(line);
    else
      appendSample(curve, parseSample(word, line));
  }
  if (kind.empty() || curve.station.empty() || curve.source.empty() || curve.datum.empty())
    fail("KIND, STATION, SOURCE and DATUM are all required");
  curve.kind = parseKind(kind);
  if (curve.samples.size() < 2)
    fail("fewer than two samples");
  return curve;
}

} // namespace leadline::routing
