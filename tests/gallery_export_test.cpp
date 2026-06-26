#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "export/gallery_export.h"
#include "test_harness.h"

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

// Экспорт галереи: непуст, поля выровнены, и БАЙТ-ИДЕНТИЧЕН при ре-экспорте (детерминизм — инвариант 106).
LL_TEST(gallery_export_deterministic_nonempty)
{
  const int n1 = exportGallery({kChart}, "gallery_test_a", 50);
  const int n2 = exportGallery({kChart}, "gallery_test_b", 50);
  CHECK(n1 == 1);
  CHECK(n2 == 1);

  const std::string ja = slurp("gallery_test_a/gallery/" + kCell + ".js");
  const std::string jb = slurp("gallery_test_b/gallery/" + kCell + ".js");
  CHECK(!ja.empty());
  CHECK(ja == jb); // детерминизм: тот же чарт -> байт-в-байт та же сцена

  // Per-cell global (пикер грузит именно эту карту) + слой классификатора + наив-поверхность для разреза.
  CHECK(ja.rfind("window.LEADLINE_GALLERY[\"" + kCell + "\"]", 0) == 0);
  CHECK(ja.find("классификатор/") != std::string::npos);
  CHECK(ja.find("поверхность/наив") != std::string::npos);
}

// Манифест перечисляет собранную карту; профиль-golden непуст (>10 проб) — иначе разрез не на чем сверять.
LL_TEST(gallery_export_manifest_and_section)
{
  CHECK(exportGallery({kChart}, "gallery_test_c", 50) == 1);

  const std::string man = slurp("gallery_test_c/manifest.js");
  CHECK(man.find("\"cell\":\"" + kCell + "\"") != std::string::npos);
  CHECK(man.find("\"faces\":") != std::string::npos);

  const std::string sec = slurp("gallery_test_c/gallery/" + kCell + ".section.txt");
  CHECK(sec.compare(0, 1, "A") == 0); // заголовок A/B/N
  CHECK(sec.find("dist,depth,wx,wy") != std::string::npos);
  CHECK(std::count(sec.begin(), sec.end(), '\n') > 14); // > ~10 проб + 4 строки заголовка
}

// Слишком мелкая/пустая карта (порог minFaces огромный) пропускается, манифест пуст -> 0 карт.
LL_TEST(gallery_export_skips_empty)
{
  CHECK(exportGallery({kChart}, "gallery_test_d", 1000000) == 0);
  const std::string man = slurp("gallery_test_d/manifest.js");
  CHECK(man.find("window.LEADLINE_MANIFEST=[]") != std::string::npos);
}
