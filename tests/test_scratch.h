#pragma once

// Route round-trip test scratch files into the build's test_scratch dir instead of the process
// cwd, so running `ctest` from the repo root (the documented way — CLAUDE.md) leaves no litter
// behind. Task #112. Uses leadline::makeDirs (mkdir -p; no std::filesystem — gcc 8.3 on the box).

#include <cstdlib>
#include <string>

#include "io_util.h"

#ifndef LEADLINE_TEST_SCRATCH_DIR
#define LEADLINE_TEST_SCRATCH_DIR ""
#endif

namespace lltest
{

inline std::string scratchRoot()
{
  // A `leadline_tests --jobs` worker sets its private directory here, so parallel cases never share files.
  const char *own = std::getenv("LEADLINE_TEST_SCRATCH");
  std::string root = own != nullptr ? own : LEADLINE_TEST_SCRATCH_DIR;
  if (root.empty())
  {
    root = "/tmp/leadline_test_scratch"; // fallback when built without a build-dir handle
  }
  leadline::makeDirs(root);
  return root;
}

// Path to scratch file `name` under the test_scratch dir (root created on first use).
inline std::string scratchPath(const std::string &name) { return scratchRoot() + "/" + name; }

// Scratch subdirectory `name`, created — for tools that write into an existing directory.
inline std::string scratchDir(const std::string &name)
{
  const std::string dir = scratchPath(name);
  leadline::makeDirs(dir);
  return dir;
}

} // namespace lltest
