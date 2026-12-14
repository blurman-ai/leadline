p="tools/crossband_bench.cpp"
s=open(p).read()
s=s.replace("  double horiz = 0.0;\n","  double horiz = 0.0;\n  double pos = 0.0; // distance to the variant's own level isobath (extracted at level + kIsoPosEps), capped\n",1)
code=r'''
// Positional truth-isobath metric: distance from each truth isobath sample to the variant surface's own isobath
// of the same level. Extracted at level + kIsoPosEps so a flat face lying exactly at the level (a false terrace)
// yields its deep edge as the isobath and is charged its width, instead of scoring a perfect depth match.
constexpr double kIsoPosEps = 1e-3;
constexpr double kIsoPosCapM = 5000.0;

void assignIsobathDistances(const Stage4Mesh &mesh, std::vector<TruthIsoSample> &samples)
{
  std::map<double, std::vector<std::size_t>> byLevel;
  for (std::size_t i = 0; i < samples.size(); ++i)
  {
    byLevel[samples[i].level].push_back(i);
  }
  for (const auto &[level, idx] : byLevel)
  {
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> segs;
    for (const Segment &sg : toSegments(contourLevel(mesh.tin, level + kIsoPosEps)))
    {
      segs.push_back({{mesh.quant.toWorldX(sg.a.x), mesh.quant.toWorldY(sg.a.y)},
                      {mesh.quant.toWorldX(sg.b.x), mesh.quant.toWorldY(sg.b.y)}});
    }
    SegmentIndex index;
    index.build(segs);
    for (const std::size_t i : idx)
    {
      std::array<double, 2> q{};
      const std::array<double, 2> p{samples[i].wx, samples[i].wy};
      samples[i].pos = index.nearest(p, q) ? std::min(kIsoPosCapM, std::hypot(q[0] - p[0], q[1] - p[1])) : kIsoPosCapM;
    }
  }
}

void reportIsobathDistances(const std::vector<TruthIsoSample> &samples)
{
  for (const bool affectedOnly : {false, true})
  {
    std::vector<double> d;
    for (const TruthIsoSample &s : samples)
    {
      if (s.bracketed && (!affectedOnly || s.affected))
      {
        d.push_back(s.pos);
      }
    }
    std::sort(d.begin(), d.end());
    const double mean = d.empty() ? 0.0 : std::accumulate(d.begin(), d.end(), 0.0) / static_cast<double>(d.size());
    std::fprintf(stderr, "XB truth_iso_pos scope=%s n=%zu mean_m=%.1f p50_m=%.1f p95_m=%.1f\n",
                 affectedOnly ? "affected150" : "all", d.size(), mean, d.empty() ? 0.0 : d[d.size() / 2],
                 d.empty() ? 0.0 : d[static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(d.size()))) - 1]);
  }
}

'''
anchor="void evalTruthIsobaths(const Stage4Mesh &mesh,"
assert anchor in s
s=s.replace(anchor, code.lstrip("\n")+anchor,1)
old="  const std::vector<TruthIsoSample> samples = sampleTruthIsobaths(ctx, truth, aff, args.isoStep);\n"
assert old in s
s=s.replace(old,"  std::vector<TruthIsoSample> samples = sampleTruthIsobaths(ctx, truth, aff, args.isoStep);\n  assignIsobathDistances(mesh, samples);\n  reportIsobathDistances(samples);\n",1)
old='os << "idx\\tlevel\\twx\\twy\\tz\\terr\\thoriz\\tbracketed\\taffected\\n";'
assert old in s, "hdr"
s=s.replace(old,'os << "idx\\tlevel\\twx\\twy\\tz\\terr\\thoriz\\tbracketed\\taffected\\tpos\\n";',1)
old="<< (s.affected ? 1 : 0) << '\\n';"
assert old in s, "row"
s=s.replace(old,"<< (s.affected ? 1 : 0) << '\\t' << s.pos << '\\n';",1)
open(p,"w").write(s)
