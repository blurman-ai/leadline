#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "export/gallery_export.h"
#include "test_harness.h"
#include "test_scratch.h"

using namespace leadline;

namespace
{

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

const std::string kChart = std::string(LEADLINE_FIXTURES_DIR) + "/real/enc_us5ny1cm_sub.chart";
const std::string kCell = "enc_us5ny1cm_sub";

} // namespace

// Gallery export: non-empty, fields aligned, and BYTE-IDENTICAL on re-export (determinism — invariant 106).
LL_TEST(gallery_export_deterministic_nonempty)
{
  const std::string da = lltest::scratchPath("gallery_test_a");
  const std::string db = lltest::scratchPath("gallery_test_b");
  const int n1 = exportGallery({kChart}, da, 50);
  const int n2 = exportGallery({kChart}, db, 50);
  CHECK(n1 == 1);
  CHECK(n2 == 1);

  const std::string ja = slurp(da + "/gallery/" + kCell + ".js");
  const std::string jb = slurp(db + "/gallery/" + kCell + ".js");
  CHECK(!ja.empty());
  CHECK(ja == jb); // determinism: same chart -> byte-identical scene

  // Per-cell global (picker loads exactly this map) + classifier layer + naive surface for section.
  CHECK(ja.rfind("window.LEADLINE_GALLERY[\"" + kCell + "\"]", 0) == 0);
  CHECK(ja.find("classifier/") != std::string::npos);
  CHECK(ja.find("surface/naive") != std::string::npos);
}

// Manifest lists collected map; profile-golden non-empty (>10 samples) — else section has nothing to check.
LL_TEST(gallery_export_manifest_and_section)
{
  const std::string dc = lltest::scratchPath("gallery_test_c");
  CHECK(exportGallery({kChart}, dc, 50) == 1);

  const std::string man = slurp(dc + "/manifest.js");
  CHECK(man.find("\"cell\":\"" + kCell + "\"") != std::string::npos);
  CHECK(man.find("\"faces\":") != std::string::npos);

  const std::string sec = slurp(dc + "/gallery/" + kCell + ".section.txt");
  CHECK(sec.compare(0, 1, "A") == 0); // header A/B/N
  CHECK(sec.find("dist,depth,wx,wy") != std::string::npos);
  CHECK(std::count(sec.begin(), sec.end(), '\n') > 14); // > ~10 samples + 4 header lines
}

// Too small/empty map (minFaces threshold huge) skipped, manifest empty -> 0 maps.
LL_TEST(gallery_export_skips_empty)
{
  const std::string dd = lltest::scratchPath("gallery_test_d");
  CHECK(exportGallery({kChart}, dd, 1000000) == 0);
  const std::string man = slurp(dd + "/manifest.js");
  CHECK(man.find("window.LEADLINE_MANIFEST=[]") != std::string::npos);
}
