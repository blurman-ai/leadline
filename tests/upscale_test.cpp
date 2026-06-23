#include <cstddef>

#include "cdt_input.h"
#include "debug/insert_probe_sink.h"
#include "interpolate/refine.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
const GridSpec kSpec{81, 81, 0.0, 0.0, 10.0, 10.0};
RefineParams forceInsert()
{
  RefineParams p;
  p.maxMeanEdge = 1.0; // крошечный порог -> все не-плоские грани кандидаты (гарантируем вставки)
  return p;
}
} // namespace

// Хук (085/040): вставка Steiner-точек отделена от вычисления и идёт через sink. ProbeInsertSink
// кладёт узел И рисует точку в probe — РОВНО вставленные точки, ни больше ни меньше. Оригиналы immutable.
LL_TEST(upscale_refine_hook_routes_inserted_to_probe)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, kSpec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const CdtInput base = cdtInputFromChart(mesh.chart);

  SceneProbe sp;
  CdtInput work = base;
  {
    ProbeInsertSink sink(work, mesh.quant, sp, "апскейл/рефайн", "#ff8a3d");
    (void)refine(mesh.tin, forceInsert(), sink); // flush точек в probe — в деструкторе sink
  }
  const std::size_t inserted = work.nodes.size() - base.nodes.size();
  REQUIRE(inserted > 0); // на этом фикстуре что-то вставляется (иначе тест бессмысленен)

  // оригиналы неизменны (только append в хвост)
  for (std::size_t i = 0; i < base.nodes.size(); ++i)
  {
    CHECK(work.nodes[i] == base.nodes[i]);
  }

  // probe получил РОВНО вставленные точки одним слоем
  std::size_t probePts = 0;
  for (const Primitive &p : sp.scene().prims)
  {
    if (p.layer == "апскейл/рефайн")
    {
      probePts += p.pts.size();
    }
  }
  CHECK(probePts == inserted);
}

// Back-compat overload refine(tin,in,params) вставляет столько же, что и хук-вариант (та же логика).
LL_TEST(upscale_refine_backcompat_matches_hook)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, kSpec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const CdtInput base = cdtInputFromChart(mesh.chart);

  const RefineResult res = refine(mesh.tin, base, forceInsert());
  const std::size_t viaBackcompat = res.input.nodes.size() - base.nodes.size();

  CdtInput work = base;
  InputSink sink(work);
  (void)refine(mesh.tin, forceInsert(), sink);
  CHECK(work.nodes.size() - base.nodes.size() == viaBackcompat);
}
