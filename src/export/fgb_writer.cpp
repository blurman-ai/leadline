#include "export/fgb_writer.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "export/json_util.h"

namespace leadline
{

namespace
{

constexpr std::uint8_t kColumnBool = 2;
constexpr std::uint8_t kColumnFloat = 9;
constexpr std::uint8_t kColumnDouble = 10;
constexpr std::uint8_t kColumnString = 11;
constexpr std::uint8_t kGeometryMultiLineString = 5;

void appendU16(std::vector<std::uint8_t> &out, std::uint16_t v)
{
  out.push_back(static_cast<std::uint8_t>(v));
  out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void appendU32(std::vector<std::uint8_t> &out, std::uint32_t v)
{
  out.push_back(static_cast<std::uint8_t>(v));
  out.push_back(static_cast<std::uint8_t>(v >> 8));
  out.push_back(static_cast<std::uint8_t>(v >> 16));
  out.push_back(static_cast<std::uint8_t>(v >> 24));
}

void appendU64(std::vector<std::uint8_t> &out, std::uint64_t v)
{
  for (int k = 0; k < 8; ++k)
  {
    out.push_back(static_cast<std::uint8_t>(v >> (8 * k)));
  }
}

void appendF64(std::vector<std::uint8_t> &out, double value)
{
  std::uint64_t bits = 0;
  static_assert(sizeof(bits) == sizeof(value), "FlatGeobuf requires 64-bit double");
  std::memcpy(&bits, &value, sizeof(bits));
  appendU64(out, bits);
}

void appendF32(std::vector<std::uint8_t> &out, float value)
{
  std::uint32_t bits = 0;
  static_assert(sizeof(bits) == sizeof(value), "FlatGeobuf requires 32-bit float");
  std::memcpy(&bits, &value, sizeof(bits));
  appendU32(out, bits);
}

void writeU16At(std::vector<std::uint8_t> &out, std::size_t at, std::uint16_t v)
{
  out[at] = static_cast<std::uint8_t>(v);
  out[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

void writeU32At(std::vector<std::uint8_t> &out, std::size_t at, std::uint32_t v)
{
  for (int k = 0; k < 4; ++k)
  {
    out[at + static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(v >> (8 * k));
  }
}

void writeU64At(std::vector<std::uint8_t> &out, std::size_t at, std::uint64_t v)
{
  for (int k = 0; k < 8; ++k)
  {
    out[at + static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(v >> (8 * k));
  }
}

struct FbField
{
  std::uint16_t id;
  std::uint8_t size;
  std::uint8_t align;
};

struct FbTable
{
  std::size_t start = 0;
  std::vector<std::size_t> fieldPos;
};

struct FbLayout
{
  std::vector<std::uint16_t> offsets;
  std::size_t end = 0;
  std::size_t maxAlign = 4;
};

FbLayout layoutTable(std::vector<FbField> fields, std::size_t fieldCount)
{
  std::sort(fields.begin(), fields.end(),
            [](const FbField &a, const FbField &b)
            {
              if (a.align != b.align)
                return a.align > b.align;
              if (a.size != b.size)
                return a.size > b.size;
              return a.id < b.id;
            });
  FbLayout layout;
  layout.offsets.resize(fieldCount, 0);
  std::size_t cursor = 4;
  for (const FbField &f : fields)
  {
    layout.maxAlign = std::max<std::size_t>(layout.maxAlign, f.align);
    cursor = (cursor + f.align - 1) & ~(static_cast<std::size_t>(f.align) - 1);
    layout.offsets[f.id] = static_cast<std::uint16_t>(cursor);
    cursor += f.size;
  }
  layout.end = cursor;
  return layout;
}

// Minimal forward FlatBuffers encoder for the fixed FlatGeobuf schema. It implements only tables,
// strings, scalar vectors and offset vectors; scalars are little-endian and aligned relative to the
// start of the unprefixed FlatBuffer, per the public FlatBuffers binary format.
class FbBuilder
{
public:
  FbBuilder() { out_.resize(4, 0); } // root uoffset placeholder

  [[nodiscard]] FbTable beginTable(const std::vector<FbField> &fields, std::size_t fieldCount)
  {
    const FbLayout layout = layoutTable(fields, fieldCount);
    padTo(layout.maxAlign);
    const std::size_t start = out_.size();
    out_.resize(start + layout.end, 0);
    FbTable table;
    table.start = start;
    table.fieldPos.resize(fieldCount, 0);
    for (std::size_t i = 0; i < fieldCount; ++i)
    {
      table.fieldPos[i] = layout.offsets[i] == 0 ? 0 : start + layout.offsets[i];
    }
    writeVtable(table, layout.offsets, static_cast<std::uint16_t>(layout.end));
    return table;
  }

  void writeU8(const FbTable &t, std::uint16_t field, std::uint8_t v) { out_[pos(t, field)] = v; }

  void writeU16(const FbTable &t, std::uint16_t field, std::uint16_t v) { writeU16At(out_, pos(t, field), v); }

  void writeU64(const FbTable &t, std::uint16_t field, std::uint64_t v) { writeU64At(out_, pos(t, field), v); }

  void link(const FbTable &t, std::uint16_t field, std::size_t target)
  {
    const std::size_t at = pos(t, field);
    if (target <= at)
    {
      throw std::logic_error("FlatBuffers uoffset target is not forward");
    }
    writeU32At(out_, at, static_cast<std::uint32_t>(target - at));
  }

  [[nodiscard]] std::size_t appendString(const std::string &s)
  {
    padTo(4);
    const std::size_t at = out_.size();
    appendU32(out_, static_cast<std::uint32_t>(s.size()));
    out_.insert(out_.end(), s.begin(), s.end());
    out_.push_back(0);
    padTo(4);
    return at;
  }

  [[nodiscard]] std::size_t appendDoubleVector(const std::vector<double> &values)
  {
    padVector(8);
    const std::size_t at = out_.size();
    appendU32(out_, static_cast<std::uint32_t>(values.size()));
    for (const double v : values)
    {
      appendF64(out_, v);
    }
    return at;
  }

  [[nodiscard]] std::size_t appendUintVector(const std::vector<std::uint32_t> &values)
  {
    padVector(4);
    const std::size_t at = out_.size();
    appendU32(out_, static_cast<std::uint32_t>(values.size()));
    for (const std::uint32_t v : values)
    {
      appendU32(out_, v);
    }
    return at;
  }

  [[nodiscard]] std::size_t appendByteVector(const std::vector<std::uint8_t> &values)
  {
    padVector(1);
    const std::size_t at = out_.size();
    appendU32(out_, static_cast<std::uint32_t>(values.size()));
    out_.insert(out_.end(), values.begin(), values.end());
    return at;
  }

  [[nodiscard]] std::size_t appendOffsetVector(std::size_t count)
  {
    padVector(4);
    const std::size_t at = out_.size();
    appendU32(out_, static_cast<std::uint32_t>(count));
    out_.resize(out_.size() + count * 4, 0);
    return at;
  }

  void linkVectorElement(std::size_t vectorAt, std::size_t index, std::size_t target)
  {
    const std::size_t at = vectorAt + 4 + index * 4;
    if (target <= at)
    {
      throw std::logic_error("FlatBuffers vector element target is not forward");
    }
    writeU32At(out_, at, static_cast<std::uint32_t>(target - at));
  }

  [[nodiscard]] std::vector<std::uint8_t> finishSizePrefixed(std::size_t root) const
  {
    std::vector<std::uint8_t> normal = out_;
    writeU32At(normal, 0, static_cast<std::uint32_t>(root));
    std::vector<std::uint8_t> out;
    appendU32(out, static_cast<std::uint32_t>(normal.size()));
    out.insert(out.end(), normal.begin(), normal.end());
    return out;
  }

private:
  std::vector<std::uint8_t> out_;

  static std::size_t alignUp(std::size_t n, std::size_t align) { return (n + align - 1) & ~(align - 1); }

  void padTo(std::size_t align)
  {
    while (out_.size() % align != 0)
    {
      out_.push_back(0);
    }
  }

  void padVector(std::size_t elementAlign)
  {
    padTo(4);
    while ((out_.size() + 4) % std::max<std::size_t>(elementAlign, 4) != 0)
    {
      out_.push_back(0);
    }
  }

  std::size_t pos(const FbTable &t, std::uint16_t field) const
  {
    const std::size_t at = t.fieldPos.at(field);
    if (at == 0)
    {
      throw std::logic_error("FlatBuffers field is absent");
    }
    return at;
  }

  void writeVtable(const FbTable &table, const std::vector<std::uint16_t> &offsets, std::uint16_t tableBytes)
  {
    padTo(2);
    const std::size_t at = out_.size();
    appendU16(out_, static_cast<std::uint16_t>(4 + offsets.size() * 2));
    appendU16(out_, tableBytes);
    for (const std::uint16_t off : offsets)
    {
      appendU16(out_, off);
    }
    const std::int64_t soffset = static_cast<std::int64_t>(table.start) - static_cast<std::int64_t>(at);
    writeU32At(out_, table.start, static_cast<std::uint32_t>(static_cast<std::int32_t>(soffset)));
  }
};

void validateLines(const std::vector<FgbIsoline> &lines)
{
  for (const FgbIsoline &line : lines)
  {
    if (line.parts.empty())
    {
      throw std::invalid_argument("FlatGeobuf isoline has no parts");
    }
    for (const auto &part : line.parts)
    {
      if (part.size() < 2)
      {
        throw std::invalid_argument("FlatGeobuf isoline part needs at least two points");
      }
    }
  }
}

std::array<double, 4> envelopeOf(const std::vector<FgbIsoline> &lines)
{
  std::array<double, 4> e = {std::numeric_limits<double>::max(), std::numeric_limits<double>::max(),
                             std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
  for (const FgbIsoline &line : lines)
  {
    for (const auto &part : line.parts)
    {
      for (const auto &p : part)
      {
        e[0] = std::min(e[0], p[0]);
        e[1] = std::min(e[1], p[1]);
        e[2] = std::max(e[2], p[0]);
        e[3] = std::max(e[3], p[1]);
      }
    }
  }
  return lines.empty() ? std::array<double, 4>{0, 0, 0, 0} : e;
}

std::size_t writeColumn(FbBuilder &b, std::size_t columnsVector, std::size_t index, const char *name, std::uint8_t type)
{
  const FbTable column = b.beginTable({{0, 4, 4}, {1, 1, 1}}, 11);
  b.linkVectorElement(columnsVector, index, column.start);
  b.link(column, 0, b.appendString(name));
  b.writeU8(column, 1, type);
  return column.start;
}

std::vector<std::uint8_t> buildHeader(const std::vector<FgbIsoline> &lines, const std::string &georef)
{
  FbBuilder b;
  const FbTable h = b.beginTable({{0, 4, 4}, {1, 4, 4}, {2, 1, 1}, {7, 4, 4}, {8, 8, 8}, {9, 2, 2}, {13, 4, 4}}, 14);
  b.link(h, 0, b.appendString("leadline-isobaths"));
  const std::array<double, 4> e = envelopeOf(lines);
  b.link(h, 1, b.appendDoubleVector({e[0], e[1], e[2], e[3]}));
  b.writeU8(h, 2, kGeometryMultiLineString);
  const std::size_t columns = b.appendOffsetVector(5);
  b.link(h, 7, columns);
  writeColumn(b, columns, 0, "level", kColumnDouble);
  writeColumn(b, columns, 1, "synthetic", kColumnBool);
  writeColumn(b, columns, 2, "confidence", kColumnFloat);
  writeColumn(b, columns, 3, "evidence", kColumnString);
  writeColumn(b, columns, 4, "min_confidence", kColumnFloat);
  b.writeU64(h, 8, lines.size());
  b.writeU16(h, 9, 0); // no packed R-tree index: features start immediately after the header
  const std::string metadata = std::string("{\"coordinate_system\":\"chart-local metres\",\"georef\":\"") +
                               jsonEscape(georef) +
                               "\",\"advisory\":\"advisory reconstruction, NOT navigational depth\"}";
  b.link(h, 13, b.appendString(metadata));
  return b.finishSizePrefixed(h.start);
}

std::vector<std::uint8_t> propertiesOf(const FgbIsoline &line)
{
  std::vector<std::uint8_t> out;
  appendU16(out, 0);
  appendF64(out, line.level);
  appendU16(out, 1);
  out.push_back(line.synthetic ? 1 : 0);
  appendU16(out, 2);
  appendF32(out, static_cast<float>(line.confidence));
  appendU16(out, 3);
  appendU32(out, static_cast<std::uint32_t>(line.evidence.size()));
  out.insert(out.end(), line.evidence.begin(), line.evidence.end());
  appendU16(out, 4);
  appendF32(out, static_cast<float>(line.minConfidence));
  return out;
}

std::vector<std::uint8_t> buildFeature(const FgbIsoline &line)
{
  std::vector<double> xy;
  std::vector<std::uint32_t> ends;
  std::uint32_t count = 0;
  for (const auto &part : line.parts)
  {
    for (const auto &p : part)
    {
      xy.push_back(p[0]);
      xy.push_back(p[1]);
    }
    count += static_cast<std::uint32_t>(part.size());
    ends.push_back(count);
  }
  FbBuilder b;
  const FbTable feature = b.beginTable({{0, 4, 4}, {1, 4, 4}}, 3);
  const FbTable geometry = b.beginTable(
      line.parts.size() > 1 ? std::vector<FbField>{{0, 4, 4}, {1, 4, 4}} : std::vector<FbField>{{1, 4, 4}}, 8);
  b.link(feature, 0, geometry.start);
  if (line.parts.size() > 1)
  {
    b.link(geometry, 0, b.appendUintVector(ends));
  }
  b.link(geometry, 1, b.appendDoubleVector(xy));
  b.link(feature, 1, b.appendByteVector(propertiesOf(line)));
  return b.finishSizePrefixed(feature.start);
}

void writeBytes(std::ostream &out, const std::vector<std::uint8_t> &bytes)
{
  out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

} // namespace

void writeFlatGeobufIsolines(const std::vector<FgbIsoline> &lines, std::ostream &out, const std::string &georef)
{
  validateLines(lines);
  const char magic[8] = {'f', 'g', 'b', 3, 'f', 'g', 'b', 1};
  out.write(magic, 8);
  writeBytes(out, buildHeader(lines, georef));
  for (const FgbIsoline &line : lines)
  {
    writeBytes(out, buildFeature(line));
  }
}

} // namespace leadline
