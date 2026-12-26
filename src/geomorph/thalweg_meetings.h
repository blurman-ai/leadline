#pragma once

#include <vector>

#include "geomorph/thalweg_line.h"

namespace leadline
{

// Following the joins from line `next` leads to `line`.
[[nodiscard]] bool comesTo(const std::vector<ThalwegLine> &lines, int next, int line);

// Lines of different drains may cross (#118): from there on they are one, the later one ends there, or the earlier one
// if the later has lines of its own beyond or leads to it.
void endAtMeetings(std::vector<ThalwegLine> &lines);

} // namespace leadline
