#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace leadline::iso8211
{
inline constexpr char kUnit = '\x1f';
inline constexpr char kField = '\x1e';
inline constexpr std::size_t kMaxRecord = 99999;

using Fields = std::vector<std::pair<std::string_view, std::string>>;

std::string record(const Fields &fields, bool descriptive = false);
void appendInteger(std::string &field, std::uint64_t value, unsigned bytes);
void appendText(std::string &field, std::string_view value);
} // namespace leadline::iso8211
