#include "export/gallery_export.h"

#include <cstdio>
#include <string>
#include <vector>

namespace leadline::cli
{

int cmdGalleryExport(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "gallery-export: usage: gallery-export <outdir> <chart> [chart...]\n");
    return 2;
  }
  std::vector<std::string> charts;
  for (int i = 3; i < argc; ++i)
  {
    charts.emplace_back(argv[i]);
  }
  return leadline::exportGallery(charts, argv[2], 50) > 0 ? 0 : 3;
}

} // namespace leadline::cli
