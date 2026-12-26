#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "export/fgb_writer.h"
#include "test_harness.h"

namespace
{

using leadline::FgbIsoline;

std::uint16_t readU16(const std::string &s, std::size_t at)
{
  return static_cast<std::uint16_t>(static_cast<unsigned char>(s[at])) |
         static_cast<std::uint16_t>(static_cast<unsigned char>(s[at + 1]) << 8);
}

std::uint32_t readU32(const std::string &s, std::size_t at)
{
  return static_cast<std::uint32_t>(static_cast<unsigned char>(s[at])) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 1])) << 8) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 2])) << 16) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 3])) << 24);
}

std::int32_t readI32(const std::string &s, std::size_t at) { return static_cast<std::int32_t>(readU32(s, at)); }

std::uint64_t readU64(const std::string &s, std::size_t at)
{
  std::uint64_t out = 0;
  for (int k = 0; k < 8; ++k)
  {
    out |= static_cast<std::uint64_t>(static_cast<unsigned char>(s[at + static_cast<std::size_t>(k)])) << (8 * k);
  }
  return out;
}

double readF64(const std::string &s, std::size_t at)
{
  const std::uint64_t bits = readU64(s, at);
  double out = 0;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}

float readF32(const std::string &s, std::size_t at)
{
  const std::uint32_t bits = readU32(s, at);
  float out = 0.0F;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}

struct FbTableView
{
  const std::string *buf;
  std::size_t pos;

  [[nodiscard]] std::size_t field(std::uint16_t id) const
  {
    const std::size_t vtable = pos - static_cast<std::size_t>(readI32(*buf, pos));
    const std::size_t slot = 4 + static_cast<std::size_t>(id) * 2;
    if (slot >= readU16(*buf, vtable))
    {
      return 0;
    }
    return readU16(*buf, vtable + slot);
  }

  [[nodiscard]] std::size_t indirect(std::uint16_t id) const
  {
    const std::size_t rel = field(id);
    if (rel == 0)
    {
      return 0;
    }
    const std::size_t at = pos + rel;
    return at + readU32(*buf, at);
  }

  [[nodiscard]] std::string str(std::uint16_t id) const
  {
    const std::size_t at = indirect(id);
    const std::uint32_t n = readU32(*buf, at);
    return buf->substr(at + 4, n);
  }

  [[nodiscard]] std::size_t vectorLen(std::uint16_t id) const
  {
    const std::size_t at = indirect(id);
    return at == 0 ? 0 : readU32(*buf, at);
  }

  [[nodiscard]] std::size_t vectorData(std::uint16_t id) const { return indirect(id) + 4; }
};

FgbIsoline sampleLine()
{
  FgbIsoline line;
  line.level = 12.5;
  line.synthetic = true;
  line.confidence = 0.75;
  line.evidence = "assumed";
  line.parts = {{{0.0, 0.0}, {10.0, 0.0}, {10.0, 5.0}}, {{20.0, 2.0}, {30.0, 4.0}}};
  return line;
}

std::string writeSample(const std::vector<FgbIsoline> &lines)
{
  std::ostringstream out;
  writeFlatGeobufIsolines(lines, out, "lon0=1450000000 lat0=-389788885 mx=87132.7 my=111320");
  return out.str();
}

FbTableView headerTable(const std::string &bytes, std::string *headerBuf)
{
  const std::uint32_t size = readU32(bytes, 8);
  *headerBuf = bytes.substr(12, size);
  return FbTableView{headerBuf, readU32(*headerBuf, 0)};
}

} // namespace

LL_TEST(fgb_header_schema_georef_and_envelope)
{
  const std::string bytes = writeSample({sampleLine()});
  REQUIRE(bytes.size() > 12);
  CHECK(bytes.compare(0, 8, "fgb\3fgb\1", 8) == 0);
  std::string headerBuf;
  const FbTableView h = headerTable(bytes, &headerBuf);
  CHECK(h.str(0) == "leadline-isobaths");
  CHECK(static_cast<unsigned char>((*h.buf)[h.pos + h.field(2)]) == 5); // MultiLineString
  CHECK(readU64(*h.buf, h.pos + h.field(8)) == 1);
  CHECK(readU16(*h.buf, h.pos + h.field(9)) == 0); // no index
  REQUIRE(h.vectorLen(1) == 4);
  const std::size_t env = h.vectorData(1);
  CHECK(readF64(*h.buf, env) == 0.0);
  CHECK(readF64(*h.buf, env + 8) == 0.0);
  CHECK(readF64(*h.buf, env + 16) == 30.0);
  CHECK(readF64(*h.buf, env + 24) == 5.0);
  REQUIRE(h.vectorLen(7) == 5);
  const std::size_t columns = h.vectorData(7);
  const char *names[5] = {"level", "synthetic", "confidence", "evidence", "min_confidence"};
  const unsigned types[5] = {10, 2, 9, 11, 9};
  for (std::size_t i = 0; i < 5; ++i)
  {
    const std::size_t elem = columns + i * 4;
    const FbTableView column{h.buf, elem + readU32(*h.buf, elem)};
    CHECK(column.str(0) == names[i]);
    CHECK(static_cast<unsigned char>((*h.buf)[column.pos + column.field(1)]) == types[i]);
  }
  const std::string metadata = h.str(13);
  CHECK(metadata.find("lon0=1450000000") != std::string::npos);
  CHECK(metadata.find("NOT navigational depth") != std::string::npos);
}

LL_TEST(fgb_feature_geometry_and_properties_roundtrip)
{
  const FgbIsoline line = sampleLine();
  const std::string bytes = writeSample({line});
  const std::uint32_t headerSize = readU32(bytes, 8);
  const std::size_t featureAt = 12 + headerSize;
  REQUIRE(featureAt + 4 < bytes.size());
  const std::uint32_t featureSize = readU32(bytes, featureAt);
  const std::string fb = bytes.substr(featureAt + 4, featureSize);
  const FbTableView feature{&fb, readU32(fb, 0)};
  const FbTableView geometry{&fb, feature.indirect(0)};
  REQUIRE(geometry.vectorLen(0) == 2);
  const std::size_t ends = geometry.vectorData(0);
  CHECK(readU32(fb, ends) == 3);
  CHECK(readU32(fb, ends + 4) == 5);
  REQUIRE(geometry.vectorLen(1) == 10);
  const std::size_t xy = geometry.vectorData(1);
  const double expected[10] = {0, 0, 10, 0, 10, 5, 20, 2, 30, 4};
  for (std::size_t i = 0; i < 10; ++i)
  {
    CHECK(readF64(fb, xy + i * 8) == expected[i]);
  }
  const std::size_t propsVec = feature.indirect(1);
  REQUIRE(readU32(fb, propsVec) == 38);
  const std::size_t p = propsVec + 4;
  CHECK(readU16(fb, p) == 0);
  CHECK(readF64(fb, p + 2) == line.level);
  CHECK(readU16(fb, p + 10) == 1);
  CHECK(static_cast<unsigned char>(fb[p + 12]) == 1);
  CHECK(readU16(fb, p + 13) == 2);
  CHECK(std::fabs(readF32(fb, p + 15) - static_cast<float>(line.confidence)) < 1e-7);
  CHECK(readU16(fb, p + 19) == 3);
  REQUIRE(readU32(fb, p + 21) == 7);
  CHECK(fb.substr(p + 25, 7) == line.evidence);
  CHECK(readU16(fb, p + 32) == 4);
  CHECK(std::fabs(readF32(fb, p + 34) - static_cast<float>(line.minConfidence)) < 1e-7);
}

LL_TEST(fgb_output_is_deterministic_and_validates_parts)
{
  CHECK(writeSample({sampleLine()}) == writeSample({sampleLine()}));
  FgbIsoline bad = sampleLine();
  bad.parts[0].resize(1);
  bool caught = false;
  try
  {
    (void)writeSample({bad});
  }
  catch (const std::invalid_argument &)
  {
    caught = true;
  }
  CHECK(caught);
}
