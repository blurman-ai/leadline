#include <fstream>
#include <sstream>
#include <string>

#include "debug/probe.h"
#include "export/probe_json.h"
#include "export/viewer_data.h"
#include "export/viewer_json.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "stage4.h"
#include "test_harness.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

bool eqPrim(const Primitive &a, const Primitive &b)
{
  return a.kind == b.kind && a.pts == b.pts && a.layer == b.layer && a.stage == b.stage && a.color == b.color &&
         a.label == b.label && a.size == b.size;
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

bool hasLayer(const DebugScene &sc, const std::string &layer, Kind kind)
{
  for (const Primitive &p : sc.prims)
  {
    if (p.layer == layer && p.kind == kind && !p.pts.empty())
    {
      return true;
    }
  }
  return false;
}

std::string p_stage(const DebugScene &sc, const std::string &layer)
{
  for (const Primitive &p : sc.prims)
  {
    if (p.layer == layer)
    {
      return p.stage;
    }
  }
  return "";
}

// Фиксированная последовательность вызовов — общий вход для тестов сбора и детерминизма.
void drawFixture(Probe &p)
{
  p.landmark("устье", Vec3{10, 20, 5}, 120.0);
  {
    const StageScope s = p.stage("geomorph");
    p.addPoints({Vec3{1, 2, 3}, Vec3{4, 5, 6}}, Attr{"geomorph/вставленные точки", "#ffd24a", 3, "-12.4"});
    p.addLine(Vec3{0, 0, 0}, Vec3{1, 1, 1}, Attr{"geomorph/TIN wireframe", "#ffffff", 0, ""});
  }
  p.addArrow(Vec3{0, 0, 0}, Vec3{2, 0, 0}, Attr{"flow/градиент", "#ffffff", 0, ""});
}

} // namespace

LL_TEST(probe_scene_collects_attributes_and_layers)
{
  SceneProbe p;
  drawFixture(p);
  const DebugScene &sc = p.scene();

  REQUIRE(sc.prims.size() == 3);
  const Primitive &pts = sc.prims[0];
  CHECK(pts.kind == Kind::Points);
  REQUIRE(pts.pts.size() == 2);
  CHECK((pts.pts[0] == Vec3{1, 2, 3}));
  CHECK(pts.layer == "geomorph/вставленные точки");
  CHECK(pts.color == "#ffd24a");
  CHECK(pts.size == 3);
  CHECK(pts.label == "-12.4");
  CHECK(pts.stage == "geomorph"); // штамп из скоупа

  CHECK(sc.prims[1].kind == Kind::Line);
  CHECK(sc.prims[1].stage == "geomorph");
  CHECK(sc.prims[1].color == "#ffffff"); // дефолт Attr

  REQUIRE(sc.landmarks.size() == 1);
  CHECK(sc.landmarks[0].name == "устье");
  CHECK((sc.landmarks[0].at == Vec3{10, 20, 5}));
  CHECK(sc.landmarks[0].radius == 120.0);
}

LL_TEST(probe_stage_scope_restores_and_registers)
{
  SceneProbe p;
  drawFixture(p);
  const DebugScene &sc = p.scene();

  // Стрелка нарисована ВНЕ скоупа -> стадия пустая (скоуп восстановился).
  CHECK(sc.prims[2].kind == Kind::Arrow);
  CHECK(sc.prims[2].stage.empty());

  // Стадия зарегистрирована один раз, в порядке появления.
  REQUIRE(sc.stages.size() == 1);
  CHECK(sc.stages[0] == "geomorph");
}

LL_TEST(probe_null_is_noop_smoke)
{
  // NullProbe не имеет наблюдаемого состояния: все методы — no-op, прогон не падает.
  NullProbe n;
  drawFixture(n);
  CHECK(true);
}

LL_TEST(probe_scene_is_deterministic)
{
  SceneProbe a;
  SceneProbe b;
  drawFixture(a);
  drawFixture(b);
  const DebugScene &x = a.scene();
  const DebugScene &y = b.scene();

  REQUIRE(x.prims.size() == y.prims.size());
  REQUIRE(x.stages == y.stages);
  REQUIRE(x.landmarks.size() == y.landmarks.size());
  for (std::size_t i = 0; i < x.prims.size(); ++i)
  {
    CHECK(eqPrim(x.prims[i], y.prims[i]));
  }
}

LL_TEST(probe_coords_stored_exact)
{
  // Probe не округляет: байт-точное хранение мировых координат (оригиналы exact).
  const double tricky = 0.1 + 0.2; // != 0.3 в double — должен дойти как есть
  const double big = 1234567.890123;
  SceneProbe p;
  p.addPoints({Vec3{tricky, big, -42.5}}, Attr{"t/p", "#ffffff", 0, ""});
  const Vec3 &v = p.scene().prims.at(0).pts.at(0);
  CHECK(v[0] == tricky);
  CHECK(v[1] == big);
  CHECK(v[2] == -42.5);
}

// ГЛАВНЫЙ инвариант (085): инструментация НЕ влияет на вывод пайплайна. Прогон buildViewerData с
// NullProbe и со SceneProbe -> сериализованный viewer_data байт-идентичен. И probe реально сработал.
LL_TEST(probe_does_not_perturb_viewer_output)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;

  NullProbe np;
  SceneProbe sp;
  const ViewerData a = buildViewerData(mesh, truth, {4, 2}, np);
  const ViewerData b = buildViewerData(mesh, truth, {4, 2}, sp);
  writeViewerJs(a, "probe_null.tmp");
  writeViewerJs(b, "probe_scene.tmp");
  CHECK(slurp("probe_null.tmp") == slurp("probe_scene.tmp")); // байт-идентичны
  CHECK(!sp.scene().prims.empty());                           // probe не пустой
}

// БАЗА (buildViewerData без фазы апскейла): только наив + контуры + дем. Геоморфа/тальвега/соундингов/
// ориентиров НЕТ — фазу не звали, её и нет.
LL_TEST(probe_base_scene_naive_contours_dem)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  const ViewerData d = buildViewerData(mesh, truth, {}, sp);
  CHECK(!d.surface.empty());
  const DebugScene &sc = sp.scene();

  CHECK(hasLayer(sc, "карта/контуры", Kind::Line)); // контуры (источник, стадия ingest)
  CHECK(p_stage(sc, "карта/контуры") == "ingest");
  CHECK(hasLayer(sc, "карта/соундинги", Kind::Points)); // соундинги — в базе (ingest, до геоморфа)
  // наив — поверхность; дем — регулярная сетка (Grid), компактнее триангуляции
  bool naive = false;
  for (const Surface &s : sc.surfaces)
  {
    naive = naive || s.name == "поверхность/наив";
  }
  CHECK(naive);
  bool dem = false;
  for (const Grid &g : sc.grids)
  {
    dem = dem || g.name == "дем/реальное дно";
  }
  CHECK(dem);
  CHECK(sc.landmarks.empty());                   // фазы апскейла нет -> ориентиров нет
  CHECK(!hasLayer(sc, "TIN/рёбра", Kind::Line)); // рёбра — в фазе апскейла

  // Синт-соундинги в экстремумах: ямы (локальный максимум глубины) и банки (минимум) присутствуют,
  // и каждая яма строго глубже каждой банки в своём окружении — здесь проверяем, что слои не пустые.
  CHECK(hasLayer(sc, "карта/соундинги-ямы", Kind::Points));
  CHECK(hasLayer(sc, "карта/соундинги-банки", Kind::Points));
}

// ФАЗА АПСКЕЙЛА (emitUpscaleScene): добавляет геоморф/тальвег поверхности + соундинги/рёбра + ориентиры.
LL_TEST(probe_upscale_scene_adds_geomorph)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  emitUpscaleScene(mesh, truth, sp);
  const DebugScene &sc = sp.scene();

  bool geo = false, thal = false;
  for (const Surface &s : sc.surfaces)
  {
    geo = geo || s.name == "поверхность/геоморф";
    thal = thal || s.name == "поверхность/тальвег";
  }
  CHECK(geo);
  CHECK(thal);
  CHECK(hasLayer(sc, "TIN/рёбра", Kind::Line)); // рёбра CDT — в фазе апскейла
  REQUIRE(!sc.landmarks.empty());
  bool deepest = false, thalweg = false;
  for (const Landmark &l : sc.landmarks)
  {
    deepest = deepest || l.name == "самое глубокое";
    thalweg = thalweg || l.name.rfind("тальвег", 0) == 0;
  }
  CHECK(deepest);
  CHECK(thalweg);
}

// Экспорт probe_scene.js детерминирован и содержит контрактные ключи + авто-слой геоморфа.
LL_TEST(probe_json_export_deterministic)
{
  const TruthField truth = sampleSeabed(SeabedParams{}, GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0});
  const Stage4Mesh &mesh = lltest::sharedAnalyticScene(GridSpec{81, 81, 0.0, 0.0, 10.0, 10.0}).mesh;
  SceneProbe sp;
  const ViewerData d = buildViewerData(mesh, truth, {4, 2}, sp);
  CHECK(!d.surface.empty());

  writeProbeJs(sp.scene(), "probe_scene_a.tmp");
  const std::string a = slurp("probe_scene_a.tmp");
  writeProbeJs(sp.scene(), "probe_scene_b.tmp");
  CHECK(a == slurp("probe_scene_b.tmp")); // ре-экспорт байт-идентичен

  for (const char *key : {"LEADLINE_PROBE", "\"bbox\"", "\"stages\"", "\"landmarks\"", "\"layers\"", "\"surfaces\"",
                          "\"z\"", "поверхность/наив", "карта/контуры", "\"kind\":\"points\"", "\"kind\":\"line\""})
  {
    CHECK(a.find(key) != std::string::npos);
  }
}
