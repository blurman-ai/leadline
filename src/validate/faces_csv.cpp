#include "validate/faces_csv.h"

#include <cstdio>

namespace leadline
{

void writeFacesCsv(const std::string &dir, const Stage4Mesh &mesh, const std::vector<std::string> &labels,
                   const std::vector<bool> &supported)
{
  std::FILE *f = std::fopen((dir + "/faces.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "ax,ay,bx,by,cx,cy,label,supported\n");
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (int i = 0; i < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++i)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(i)];
    std::fprintf(f, "%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s,%d\n", mesh.quant.toWorldX(v[t.a].x),
                 mesh.quant.toWorldY(v[t.a].y), mesh.quant.toWorldX(v[t.b].x), mesh.quant.toWorldY(v[t.b].y),
                 mesh.quant.toWorldX(v[t.c].x), mesh.quant.toWorldY(v[t.c].y),
                 labels[static_cast<std::size_t>(i)].c_str(), supported[static_cast<std::size_t>(i)] ? 1 : 0);
  }
  std::fclose(f);
  std::printf("wrote %s/faces.csv (%zu faces)\n", dir.c_str(), mesh.tin.ct.mesh.triangles.size());
}

} // namespace leadline
