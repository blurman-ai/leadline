p="src/interpolate/tension_surface.cpp"
s=open(p).read()
i=s.index("  auto freeNorm = [&](const std::vector<double> &v)")
j=s.index("  int it = 0;\n  for (; it < cfg.maxIters && rz > 1e-18; ++it)")
s=s[:i]+s[j:]
i=s.index("  if (std::getenv(\"LL_DIAG\") != nullptr)\n  {\n    // DIAG(t/195-solver-diag): true residual")
j=s.index("  return it;\n}", i)
s=s[:i]+"  reportPcgResidual(wk, cfg, z, it);\n"+s[j:]
helper='''// Diagnostic (LL_DIAG env): true residual b - Hz on free nodes after the capped PCG, absolute and relative to b.
void reportPcgResidual(PcgWork &wk, const TensionSolveCfg &cfg, const std::vector<double> &z, int iters)
{
  if (std::getenv("LL_DIAG") == nullptr)
  {
    return;
  }
  std::vector<double> hz;
  applyTensionH(wk, z, hz);
  const bool hasRhs = cfg.rhsPen != nullptr && !cfg.rhsPen->empty();
  double bn = 0.0;
  double rn = 0.0;
  for (std::size_t i = static_cast<std::size_t>(cfg.origN); i < z.size(); ++i)
  {
    const double b = hasRhs ? (*cfg.rhsPen)[i] : 0.0;
    bn += b * b;
    rn += (b - hz[i]) * (b - hz[i]);
  }
  std::fprintf(stderr, "DIAG pcg iters=%d free=%zu rN=%.6g rN/b=%.6g\\n", iters,
               z.size() - static_cast<std::size_t>(cfg.origN), std::sqrt(rn),
               std::sqrt(rn) / std::max(1e-300, std::sqrt(bn)));
}

int solveTensionPcg('''
s=s.replace("int solveTensionPcg(",helper,1)
old='''void solveFieldInSpace(const GeomorphCtx &gctx, const CotanGraph &g, const std::vector<double> &zP1,
                       const std::vector<double> &zRef, double effPower, TensionSurfaceResult &out)
{
  const int origN = out.stats.originalNodes;'''
new='''// Height vectors of one solve: zP1 holds the solve input (originals exact, free nodes = proposal heights);
// zRef is the reference the contour-slope penalty reads (#195: original-TIN P1 by default).
struct SolveHeights
{
  const std::vector<double> *zP1 = nullptr;
  const std::vector<double> *zRef = nullptr;
  double effPower = 1.0;
};

void solveFieldInSpace(const GeomorphCtx &gctx, const CotanGraph &g, const SolveHeights &h, TensionSurfaceResult &out)
{
  const std::vector<double> &zP1 = *h.zP1;
  const double effPower = h.effPower;
  const int origN = out.stats.originalNodes;'''
assert old in s; s=s.replace(old,new)
old="  std::vector<double> zRefWork = zRef;"
assert old in s; s=s.replace(old,"  std::vector<double> zRefWork = *h.zRef;")
old='''  const std::vector<double> trueP1 = originalTinP1(gctx, out);
  if (std::getenv("LL_DIAG_P1RESET") != nullptr)
  {
    std::fprintf(stderr, "DIAG P1RESET active: free-node initial heights replaced by original-TIN P1\\n");
    out.input.depth = trueP1;
  }
'''
assert old in s; s=s.replace(old,"  const std::vector<double> trueP1 = originalTinP1(gctx, out);\n")
old='''  if (std::getenv("LL_DIAG") != nullptr)
    std::fprintf(stderr, "DIAG effPower=%.6f adaptive=%d\\n", effPower, useAdaptive ? 1 : 0);
  solveFieldInSpace(gctx, g, zP1, zRef, effPower, out);'''
assert old in s; s=s.replace(old,"  solveFieldInSpace(gctx, g, SolveHeights{&zP1, &zRef, effPower}, out);")
i=s.index('''  if (std::getenv("LL_DIAG") != nullptr)
  {
    std::fprintf(stderr, "DIAG final audit:''')
j=s.index("  out.tin = buildTinField(ct, out.input.depth);", i)
s=s[:i]+"  reportSolveAudit(out, effPower, p.referenceFromOriginals);\n"+s[j:]
helper='''// Diagnostic (LL_DIAG env): depth power and the honest P1 audit of one solve.
void reportSolveAudit(const TensionSurfaceResult &out, double effPower, bool refOriginals)
{
  if (std::getenv("LL_DIAG") != nullptr)
  {
    std::fprintf(stderr, "DIAG effPower=%.6f\\nDIAG final audit: nonP1_vs_trueP1=%d coplanar_vs_trueP1=%d of %d ref_originals=%d\\n",
                 effPower, out.stats.nonP1FreeNodes, out.stats.coplanarFreeNodes, out.stats.freeNodes,
                 refOriginals ? 1 : 0);
  }
}

void solveAndClampDepths('''
s=s.replace("void solveAndClampDepths(",helper,1)
open(p,"w").write(s)
