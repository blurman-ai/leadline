p="tools/crossband_bench.cpp"
s=open(p).read()
old="  std::string isoRecordsPath; // --iso-records PATH: per-sample truth-isobath table (A/B joins)\n"
assert old in s
s=s.replace(old, old+"  std::string sectionPath;     // --section X1 Y1 X2 Y2 PATH: surface + containing-face corners along a line\n  std::array<double, 4> section{};\n",1)
old='''    else if (arg == "--iso-records" && i + 1 < argc)
    {
      a.isoRecordsPath = argv[++i];
    }'''
assert old in s
s=s.replace(old, old+'''
    else if (arg == "--section" && i + 5 < argc)
    {
      for (double &v : a.section)
      {
        v = std::atof(argv[++i]);
      }
      a.sectionPath = argv[++i];
    }''',1)
code=r'''
// Diagnostic section (#195 GR4 dig): every 5 m along (x1,y1)->(x2,y2) the variant surface depth and the three
// corners of the containing face (inserted or original, depth, distance), so a reader sees which vertex
// carries the shape at that point.
void writeSection(const Stage4Mesh &mesh, const std::vector<Point> &inserted, const Args &args)
{
  std::set<std::pair<std::int64_t, std::int64_t>> ins;
  for (const Point &p : inserted)
  {
    ins.insert({p.x, p.y});
  }
  const auto &[x1, y1, x2, y2] = args.section;
  const int n = std::max(1, static_cast<int>(std::ceil(std::hypot(x2 - x1, y2 - y1) / 5.0)));
  std::ofstream os(args.sectionPath);
  os << "s\twx\twy\tz\tc0_ins\tc0_z\tc0_d\tc1_ins\tc1_z\tc1_d\tc2_ins\tc2_z\tc2_d\n";
  int hint = 0;
  for (int k = 0; k <= n; ++k)
  {
    const double t = static_cast<double>(k) / n;
    const double wx = x1 + t * (x2 - x1);
    const double wy = y1 + t * (y2 - y1);
    const Point q = mesh.quant.toGrid(wx, wy);
    const int f = locateFace(mesh.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    os << t * std::hypot(x2 - x1, y2 - y1) << '\t' << wx << '\t' << wy << '\t' << baryDepth(mesh.tin, f, q);
    const Triangle &tri = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (const int vi : {tri.a, tri.b, tri.c})
    {
      const Point &v = mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
      const double d = std::hypot(mesh.quant.toWorldX(v.x) - wx, mesh.quant.toWorldY(v.y) - wy);
      os << '\t' << (ins.count({v.x, v.y}) != 0 ? 1 : 0) << '\t' << mesh.tin.depth[static_cast<std::size_t>(vi)] << '\t'
         << d;
    }
    os << '\n';
  }
}
'''
anchor="// ---- Stratified error diagnostics (enc_breakthrough)"
s=s.replace(anchor, code.lstrip("\n")+"\n"+anchor,1)
old="    evalTruthIsobaths(mesh, truth, aff, built.inserted, isoArgs);\n  }\n"
assert old in s
s=s.replace(old, old+"  if (!args.sectionPath.empty())\n  {\n    writeSection(mesh, built.inserted, args);\n  }\n",1)
if "#include <set>" not in s:
    s=s.replace("#include <string>\n","#include <set>\n#include <string>\n",1)
open(p,"w").write(s)
