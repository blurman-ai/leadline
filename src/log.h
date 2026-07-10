#pragma once

#include <cstdio>

// Runtime-tagged diagnostic logging (gm lineage, author 2026-07-10): a category is a TAG string
// enabled via the LL_LOG environment variable — comma-separated tag list or "all". No rebuild and
// no commenting-out to toggle; a disabled tag costs one lookup. Output goes to stderr and is
// DIAGNOSTICS only, never pipeline output (byte-determinism of outputs is unaffected).
// Usage:  LL_LOG("SKELETON", "pockets=%d pit=%d", n, pit);   then run with LL_LOG=SKELETON (env).
// Adding a category = just using a new tag string; keep tags UPPER_SNAKE and grep-able.

namespace leadline
{

// True if tag is listed in the LL_LOG environment variable (or LL_LOG=all). Reads env once.
[[nodiscard]] bool logTagEnabled(const char *tag);

// Pure membership test "tag ∈ comma-separated list" (exact match, no substrings) — the parsing
// core of logTagEnabled, exposed for tests (env-independent).
[[nodiscard]] bool logTagInList(const char *list, const char *tag);

} // namespace leadline

#define LL_LOG(tag, ...)                                                                                               \
  do                                                                                                                   \
  {                                                                                                                    \
    if (leadline::logTagEnabled(tag))                                                                                  \
    {                                                                                                                  \
      std::fprintf(stderr, "[%s] ", tag);                                                                              \
      std::fprintf(stderr, __VA_ARGS__);                                                                               \
      std::fputc('\n', stderr);                                                                                        \
    }                                                                                                                  \
  } while (0)
