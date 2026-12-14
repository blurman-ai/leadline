#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <vector>

#include "chart_ops.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed_verif.h"
#include "tin_build.h"
#include "tin_face.h"
using namespace leadline;

std::vector<Segment> closedRingBoundary(const ContourLine &line)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
    out.push_back(Segment{line.pts[i], line.pts[(i + 1) % line.pts.size()]});
  return out;
}

bool insideRing(const std::vector<Segment> &ring, Point p)
{
  return boundaryContainsPoint(ring, static_cast<double>(p.x), static_cast<double>(p.y));
}

void printSchedulerZeroDiagnostic(const SparseChart &chart, const SurfaceParams &sp)
{
  const ContourGraph graph = buildContourGraph(chart);
  const ContourLine *ringLine = nullptr;
  for (const ContourLine &line : graph.lines)
    if (line.closed && line.level == 10.0)
      ringLine = &line;
  if (ringLine == nullptr)
  {
    std::printf("SCHEDZERO error=no_closed_10m_ring\n");
    return;
  }
  const std::vector<Segment> ring = closedRingBoundary(*ringLine);
  const CdtInput in = cdtInputFromChart(chart);
  ChartEvidence evidence(chart, in, sp.scheduler);
  InsertScheduler sched(in, evidence.sources(), chart, sp.scheduler);
  int faces = 0;
  int flat = 0;
  int coarseFlat = 0;
  int earNoPolarity = 0;
  int coarsePath = 0;
  int earPath = 0;
  int printed = 0;
  for (int face = 0; face < sched.mesh().faceCount(); ++face)
  {
    const P1Triangle tri = sched.mesh().faceP1(face);
    const Point c = centroid(tri);
    if (!insideRing(ring, c))
      continue;
    const FaceEvidenceDiagnostic d = evidence.diagnoseFace(sched.mesh(), face);
    ++faces;
    flat += d.flat ? 1 : 0;
    coarseFlat += d.coarse == CoarseDiagnostic::FlatFace ? 1 : 0;
    earNoPolarity += d.ear == EarDiagnostic::NoPolarity ? 1 : 0;
    coarsePath += d.coarse == CoarseDiagnostic::CandidatePath ? 1 : 0;
    earPath += d.ear == EarDiagnostic::CandidatePath ? 1 : 0;
    if (printed < 12)
    {
      std::printf("FACEZERO face=%d centroid_world_m=%.1f,%.1f flat=%d coarse=%s cw=%.2f cr=%.3f ear=%s rung=%d "
                  "polarity=%d ew=%.2f er=%.3f\n",
                  face, static_cast<double>(c.x) / 1000.0, static_cast<double>(c.y) / 1000.0, d.flat ? 1 : 0,
                  coarseDiagnosticName(d.coarse), d.coarseWidthM, d.coarseRatio, earDiagnosticName(d.ear), d.earRung,
                  d.earPolarity ? 1 : 0, d.earWidthM, d.earRatio);
      ++printed;
    }
  }
  sched.run();
  for (const ClosedPocketSeed &seed : evidence.closedPocketSeeds())
  {
    std::printf("BOOTSEED line=%d level=%.1f world_m=%.1f,%.1f z=%.4f dist=%.2f width=%.2f gap=%.2f deeper=%d "
                "slope=%.6f bracket=%.3f..%.3f\n",
                seed.lineIndex, seed.level, static_cast<double>(seed.point.x) / chart.scaleX,
                static_cast<double>(seed.point.y) / chart.scaleY, seed.z, seed.distanceToRingM, seed.widthM, seed.gapM,
                seed.deeper ? 1 : 0, seed.exteriorSlope, seed.bracketLo, seed.bracketHi);
  }
  int auditInside = 0;
  int generatedInside = 0;
  int insertedInside = 0;
  int rejectedInside = 0;
  for (const AuditRow &row : sched.audit())
  {
    const Point p{static_cast<std::int64_t>(row.x), static_cast<std::int64_t>(row.y)};
    if (!insideRing(ring, p))
      continue;
    ++auditInside;
    generatedInside += row.event == AuditEvent::Generated || row.event == AuditEvent::Regenerated ? 1 : 0;
    insertedInside += row.event == AuditEvent::Inserted ? 1 : 0;
    rejectedInside += row.event == AuditEvent::Rejected ? 1 : 0;
  }
  std::printf(
      "SCHEDZERO faces=%d flat=%d coarse_flat=%d coarse_candidatepath=%d ear_nopolarity=%d ear_candidatepath=%d "
      "audit_inside=%d generated_inside=%d inserted_inside=%d rejected_inside=%d inserted=%d pending=%d "
      "pocket_seeds=%zu\n",
      faces, flat, coarseFlat, coarsePath, earNoPolarity, earPath, auditInside, generatedInside, insertedInside,
      rejectedInside, sched.stats().inserted, sched.stats().pending, evidence.closedPocketSeeds().size());
}

int main()
{
  VerifSeabedParams p;
  GridSpec spec{201, 201, 0, 0, 5, 5};
  TruthField truth = sampleVerifSeabed(p, spec);
  Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {2, 5, 10};
  opts.soundingStep = 10;
  opts.depareZmin = 2;
  opts.depareZmax = 10;
  SparseChart chart = buildBlindPitVerifChart(truth, p, quant, opts);
  SurfaceParams sp;
  sp.densify.maxDepth = 0.0;
  sp.tension.minSpacingM = 10.0;
  sp.tension.maxSpacingM = 40.0;
  sp.tension.odtIters = 1;
  sp.tension.pcgIters = 250;
  sp.tension.harmonicWarmIters = 100;
  sp.tension.maxFreeNodes = 12000;
  CdtInput baseInput = cdtInputFromChart(chart);
  ConstrainedTriangulation baseCt = delaunayConstrained(baseInput.nodes, baseInput.constraints);
  TinField baseTin = buildTinField(std::move(baseCt), baseInput.depth);
  printSchedulerZeroDiagnostic(chart, sp);
  for (surface::SurfaceMethod m : {surface::SurfaceMethod::Naive, surface::SurfaceMethod::Canonical,
                                   surface::SurfaceMethod::Strip, surface::SurfaceMethod::Tension})
  {
    SurfaceBuild b = buildSurface(chart, m, sp);
    Dcel d = buildDcel(b.tin.ct);
    std::printf("METHOD %s nodes=%zu orig=%d detail=%s\n", surfaceMethodInfo(m).name, b.input.nodes.size(),
                b.originalNodeCount, b.detail.c_str());
    if (m == surface::SurfaceMethod::Canonical || m == surface::SurfaceMethod::Tension)
    {
      ClosedContourDiagnostics dg = diagnoseClosedContourGuidance(baseTin, chart, quant, b.input, b.originalNodeCount);
      for (const ClosedContourRingDiagnostic &r : dg.rings)
        std::printf("RINGDIAG %s level=%.1f centroid_world_m=%.1f,%.1f interior=%d/%d free=%d guided=%d reject=%s\n",
                    surfaceMethodInfo(m).name, r.level, r.centroidWorldX, r.centroidWorldY, r.interiorSoundings,
                    r.interiorContourVertices, r.freeNodesInside, r.guidedNodes, closedContourRejectName(r.reject));
    }
    double center = 0;
    int inside = 0, shelf = 0;
    double maxz = -1;
    for (double x = 700; x <= 860; x += 2.5)
    {
      Point pt = quant.toGrid(x, p.pitY);
      std::optional<double> z = sampleDepth(b.tin, d, pt);
      double zt = verifSeabedDepth(p, x, p.pitY);
      if (z)
      {
        std::printf("ROW %s %.1f %.6f %.6f\n", surfaceMethodInfo(m).name, x, *z, zt);
        if (x > 742 && x < 818)
        {
          ++inside;
          if (*z < 10.03)
            ++shelf;
          maxz = std::max(maxz, *z);
          if (x == 780)
            center = *z;
        }
      }
    }
    std::printf("METRIC %s inside=%d shelf=%d maxz=%.4f truthcenter=%.4f frac=%.3f\n", surfaceMethodInfo(m).name,
                inside, shelf, maxz, verifSeabedDepth(p, p.pitX, p.pitY),
                (maxz - 10) / (verifSeabedDepth(p, p.pitX, p.pitY) - 10));
  }
}
