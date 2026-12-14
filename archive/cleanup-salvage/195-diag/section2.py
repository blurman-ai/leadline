p="tools/crossband_bench.cpp"
s=open(p).read()
i=s.index("    const Triangle &tri = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];")
j=s.index("    os << '\\n';", i)
s=s[:i]+"    writeFaceCorners(os, mesh, ins, f, {wx, wy});\n"+s[j:]
helper='''using GridKeySet = std::set<std::pair<std::int64_t, std::int64_t>>;

// One section row's face corners: inserted flag, depth and distance of each corner of face f.
void writeFaceCorners(std::ofstream &os, const Stage4Mesh &mesh, const GridKeySet &ins, int f,
                      const std::array<double, 2> &w)
{
  const Triangle &tri = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  for (const int vi : {tri.a, tri.b, tri.c})
  {
    const Point &v = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
    const double d = std::hypot(mesh.quant.toWorldX(v.x) - w[0], mesh.quant.toWorldY(v.y) - w[1]);
    os << '\\t' << (ins.count({v.x, v.y}) != 0 ? 1 : 0) << '\\t' << mesh.tin.depth[static_cast<std::size_t>(vi)] << '\\t'
       << d;
  }
}

'''
anchor="// Diagnostic section (#195 GR4 dig)"
s=s.replace(anchor, helper+anchor,1)
s=s.replace("  std::set<std::pair<std::int64_t, std::int64_t>> ins;\n","  GridKeySet ins;\n",1)
open(p,"w").write(s)
