p="tools/crossband_bench.cpp"
s=open(p).read()
code=r'''
// ---- Truth-isobath axis (#195 follow-up): the Band-5 chart's own isobaths, sampled where the truth chart
// draws them (so the population is clipped to truth coverage by construction), evaluated on the variant
// surface. err = z(variant) - level; horiz = |err| / local face slope, a local estimate of how far the
// variant's level-L isobath sits from the truth isobath. Identical sample order for every variant of a
// pair, so --iso-records tables join point by point (A/B between variants, no naive normalization).
struct TruthIsoSample
{
  std::size_t idx = 0;
  double level = 0.0;
  double wx = 0.0;
  double wy = 0.0;
  double z = 0.0;
  double err = 0.0;
  double horiz = 0.0;
  bool bracketed = false;
  bool affected = false;
};

struct TruthIsoCtx
{
  const Stage4Mesh *mesh = nullptr;
  const strip_detail::SoundingGrid *steiner = nullptr;
  double ladderMin = 0.0;
  double ladderMax = 0.0;
  int hint = 0;
};

// Magnitude of the P1 gradient of face f in metres of depth per world metre.
double faceSlopeMag(const Stage4Mesh &mesh, int f)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const auto wx = [&](int i) { return mesh.quant.toWorldX(v[static_cast<std::size_t>(i)].x); };
  const auto wy = [&](int i) { return mesh.quant.toWorldY(v[static_cast<std::size_t>(i)].y); };
  const auto z = [&](int i) { return mesh.tin.depth[static_cast<std::size_t>(i)]; };
  const double x21 = wx(t.b) - wx(t.a), x31 = wx(t.c) - wx(t.a);
  const double y21 = wy(t.b) - wy(t.a), y31 = wy(t.c) - wy(t.a);
  const double z21 = z(t.b) - z(t.a), z31 = z(t.c) - z(t.a);
  const double det = x21 * y31 - x31 * y21;
  if (std::abs(det) < 1e-12)
  {
    return 0.0;
  }
  return std::hypot((z21 * y31 - z31 * y21) / det, (x21 * z31 - x31 * z21) / det);
}

void sampleTruthPoint(TruthIsoCtx &ctx, double level, double wx, double wy, std::vector<TruthIsoSample> &out)
{
  const Stage4Mesh &mesh = *ctx.mesh;
  const Point q = mesh.quant.toGrid(wx, wy);
  const int f = locateFace(mesh.dcel, q, ctx.hint);
  if (f < 0)
  {
    return;
  }
  ctx.hint = f;
  TruthIsoSample s;
  s.idx = out.size();
  s.level = level;
  s.wx = wx;
  s.wy = wy;
  s.z = baryDepth(mesh.tin, f, q);
  s.err = s.z - level;
  s.horiz = std::min(5000.0, std::abs(s.err) / std::max(1e-6, faceSlopeMag(mesh, f)));
  s.bracketed = level >= ctx.ladderMin && level <= ctx.ladderMax;
  s.affected = ctx.steiner->nearestWithinM(q, 150.0) <= 150.0;
  out.push_back(s);
}

std::vector<TruthIsoSample> sampleTruthIsobaths(TruthIsoCtx &ctx, const SparseChart &truth, const Affine &aff,
                                                double stepM)
{
  std::vector<TruthIsoSample> out;
  for (const Contour &c : truth.contours)
  {
    if (c.level <= 0.0)
    {
      continue; // coastline datum: a wall in the coarse chart, not an interpolated isobath
    }
    for (const Segment &sg : c.segments)
    {
      const double ax = aff.sx * static_cast<double>(sg.a.x) / truth.scaleX + aff.tx;
      const double ay = aff.sy * static_cast<double>(sg.a.y) / truth.scaleY + aff.ty;
      const double bx = aff.sx * static_cast<double>(sg.b.x) / truth.scaleX + aff.tx;
      const double by = aff.sy * static_cast<double>(sg.b.y) / truth.scaleY + aff.ty;
      const int n = std::max(1, static_cast<int>(std::ceil(std::hypot(bx - ax, by - ay) / stepM)));
      for (int k = 0; k < n; ++k)
      {
        const double t = static_cast<double>(k) / n;
        sampleTruthPoint(ctx, c.level, ax + t * (bx - ax), ay + t * (by - ay), out);
      }
    }
  }
  return out;
}

struct TruthIsoStats
{
  int n = 0;
  double meanAbs = 0.0;
  double bias = 0.0;
  double horizMean = 0.0;
  double horizP50 = 0.0;
  double horizP95 = 0.0;
};

TruthIsoStats truthIsoStats(const std::vector<TruthIsoSample> &v, bool affectedOnly)
{
  TruthIsoStats st;
  std::vector<double> h;
  for (const TruthIsoSample &s : v)
  {
    if (!s.bracketed || (affectedOnly && !s.affected))
    {
      continue;
    }
    ++st.n;
    st.meanAbs += std::abs(s.err);
    st.bias += s.err;
    h.push_back(s.horiz);
  }
  if (st.n == 0)
  {
    return st;
  }
  st.meanAbs /= st.n;
  st.bias /= st.n;
  st.horizMean = std::accumulate(h.begin(), h.end(), 0.0) / static_cast<double>(h.size());
  std::sort(h.begin(), h.end());
  st.horizP50 = h[h.size() / 2];
  st.horizP95 = h[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(h.size()))) - 1];
  return st;
}

void writeTruthIsoRecords(const std::string &path, const std::vector<TruthIsoSample> &v)
{
  std::ofstream os(path);
  os << "idx\tlevel\twx\twy\tz\terr\thoriz\tbracketed\taffected\n";
  for (const TruthIsoSample &s : v)
  {
    os << s.idx << '\t' << s.level << '\t' << s.wx << '\t' << s.wy << '\t' << s.z << '\t' << s.err << '\t'
       << s.horiz << '\t' << (s.bracketed ? 1 : 0) << '\t' << (s.affected ? 1 : 0) << '\n';
  }
}

void evalTruthIsobaths(const Stage4Mesh &mesh, const SparseChart &truth, const Affine &aff,
                       const std::vector<Point> &inserted, const Args &args)
{
  std::vector<Sounding> steinerSnd;
  for (const Point &p : inserted)
  {
    steinerSnd.push_back(Sounding{p, 0.0, SoundingRole::Cartographic});
  }
  const strip_detail::SoundingGrid steinerGrid(steinerSnd, mesh.quant, 50.0);
  TruthIsoCtx ctx{&mesh, &steinerGrid, args.ladderMin, args.ladderMax, 0};
  const std::vector<TruthIsoSample> samples = sampleTruthIsobaths(ctx, truth, aff, args.isoStep);
  for (const bool affectedOnly : {false, true})
  {
    const TruthIsoStats st = truthIsoStats(samples, affectedOnly);
    std::fprintf(stderr,
                 "XB truth_iso scope=%s n=%d mean_abs=%.3f bias=%.3f horiz_mean=%.1f horiz_p50=%.1f horiz_p95=%.1f\n",
                 affectedOnly ? "affected150" : "all", st.n, st.meanAbs, st.bias, st.horizMean, st.horizP50,
                 st.horizP95);
  }
  if (!args.isoRecordsPath.empty())
  {
    writeTruthIsoRecords(args.isoRecordsPath, samples);
  }
}
'''
anchor="// ---- Stratified error diagnostics (enc_breakthrough)"
assert anchor in s
s=s.replace(anchor, code.lstrip("\n")+"\n"+anchor,1)
old="  std::string recordsPath;     // --records PATH: per-truth-sounding table for the two-axis summarizer\n"
assert old in s
s=s.replace(old, old+"  std::string isoRecordsPath;  // --iso-records PATH: per-sample truth-isobath table (A/B joins)\n  double ladderMin = 0.0;      // coarse ladder bounds, filled after the charts load\n  double ladderMax = 0.0;\n",1)
old='''    else if (arg == "--records" && i + 1 < argc)
    {
      a.recordsPath = argv[++i];
    }'''
assert old in s
s=s.replace(old, old+'''
    else if (arg == "--iso-records" && i + 1 < argc)
    {
      a.isoRecordsPath = argv[++i];
    }''',1)
old="  stratifySoundings(mesh, truth, coarse, aff, built.inserted, args);\n"
assert old in s
s=s.replace(old, old+"  {\n    Args isoArgs = args;\n    isoArgs.ladderMin = ladderMin;\n    isoArgs.ladderMax = ladderMax;\n    evalTruthIsobaths(mesh, truth, aff, built.inserted, isoArgs);\n  }\n",1)
s=s.replace("[--records PATH] [--holdout-plot PATH]","[--records PATH] [--iso-records PATH] [--holdout-plot PATH]",1)
open(p,"w").write(s)
