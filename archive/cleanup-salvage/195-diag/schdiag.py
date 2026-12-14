p="src/densify.cpp"
s=open(p).read()
code=r'''
// #195 zone-B diagnostic, off unless LL_SCHED_DIAG=PREFIX: per-face evidence diagnosis of the initial and the
// final mesh (why a face proposes nothing) and the scheduler journal, in world metres. One file set per call.
void dumpFaceDiag(const ChartEvidence &evidence, const LiveCdt &mesh, const Quantizer &q, const std::string &path)
{
  std::ofstream os(path);
  os << "face\twx\twy\tdepth\tmeanEdge\tflat\tcoarse\twidth\tratio\tear\tzmin\tzmax\n";
  for (int f = 0; f < mesh.faceCount(); ++f)
  {
    const FaceEvidenceDiagnostic d = evidence.diagnoseFace(mesh, f);
    const P1Triangle t = mesh.faceP1(f);
    os << f << '\t' << q.toWorldX(d.centroid.x) << '\t' << q.toWorldY(d.centroid.y) << '\t' << d.depth << '\t'
       << d.meanEdgeM << '\t' << (d.flat ? 1 : 0) << '\t' << coarseDiagnosticName(d.coarse) << '\t' << d.coarseWidthM
       << '\t' << d.coarseRatio << '\t' << earDiagnosticName(d.ear) << '\t' << std::min({t.za, t.zb, t.zc}) << '\t'
       << std::max({t.za, t.zb, t.zc}) << '\n';
  }
}

void dumpAudit(const std::vector<AuditRow> &audit, const Quantizer &q, const std::string &path)
{
  std::ofstream os(path);
  os << "step\tserial\tkind\tevent\treason\twx\twy\tz\tlo\thi\tbenefit\tpriority\tmeanEdge\ttarget\n";
  for (const AuditRow &r : audit)
  {
    os << r.step << '\t' << r.serial << '\t' << insertKindName(r.kind) << '\t' << auditEventName(r.event) << '\t'
       << rejectReasonName(r.reason) << '\t' << q.toWorldX(static_cast<std::int64_t>(r.x)) << '\t'
       << q.toWorldY(static_cast<std::int64_t>(r.y)) << '\t' << r.z << '\t' << r.bracketLo << '\t' << r.bracketHi
       << '\t' << r.benefitM << '\t' << r.priority << '\t' << r.meanEdgeM << '\t' << r.targetM << '\n';
  }
}

'''
anchor="} // namespace\n\nCanonicalSurface buildCanonicalSurface("
assert anchor in s
s=s.replace(anchor, code.lstrip("\n")+anchor,1)
old="  InsertScheduler sched(in, sources, chart, params);\n  sched.run();\n"
assert old in s
new='''  InsertScheduler sched(in, sources, chart, params);
  static int diagCall = 0;
  const char *diagPrefix = std::getenv("LL_SCHED_DIAG");
  const std::string diagBase = diagPrefix != nullptr ? std::string(diagPrefix) + "." + std::to_string(diagCall++) : "";
  const Quantizer diagQ(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  if (!diagBase.empty())
  {
    dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces0.tsv");
  }
  sched.run();
  if (!diagBase.empty())
  {
    dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces1.tsv");
    dumpAudit(sched.audit(), diagQ, diagBase + ".audit.tsv");
  }
'''
s=s.replace(old,new,1)
s=s.replace("#include <cmath>\n","#include <cmath>\n#include <cstdlib>\n#include <fstream>\n",1)
open(p,"w").write(s)
