#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace leadline
{

// Debug-draw probe (085): пайплайн во время прогона сам «рисует» отладочные примитивы через
// инжектированную ссылку, как логгер. Инструментация НЕ влияет на вывод пайплайна (NullProbe —
// no-op дефолт, прогон байт-идентичен) и не становится зависимостью ядра (predicates/dcel/cdt
// probe не знают — только стадии-обёртки и геоморф-операторы). Координаты — МИРОВЫЕ (z = глубина,
// как соундинги); probe не округляет, оригиналы exact. Вьювер применяет своё pos()/vexag.

using Vec3 = std::array<double, 3>; // [x, y, depth] в мировых координатах
using Vec2 = std::array<double, 2>; // [x, y] в мировых координатах

enum class Kind
{
  Points,
  Line,
  Polyline,
  Arrow,
  Faces, // pts группируются по тройкам — один треугольник на тройку
  Label
};

// Атрибуты примитива. layer в формате "группа/подпись" -> вьювер строит дерево чекбоксов сам.
struct Attr
{
  std::string layer;
  std::string color = "#ffffff";
  double size = 0;   // 0 = дефолт вьювера
  std::string label; // подпись (глубина, имя фичи); пусто = нет
};

// Один нарисованный примитив (passive data carrier). Порядок в DebugScene = порядок вызовов.
struct Primitive
{
  Kind kind;
  std::vector<Vec3> pts;
  std::string layer;
  std::string stage; // стадия-источник (скоуп probe.stage(...))
  std::string color;
  std::string label;
  double size = 0;
};

// Одна ИМЕНОВАННАЯ поверхность = один слой (085: код добавляет именованные сущности, они и есть слои).
// Индексированный меш + per-vertex глубина z; цвет по глубине строит вьювер. Каждая поверхность
// (наив/геоморф/тальвег/...) эмитится отдельным addSurface — вьювер только рендерит список.
struct Surface
{
  std::string name; // имя-слой, формат "группа/подпись" ("поверхность/геоморф")
  std::string stage; // стадия-источник
  std::vector<Vec2> verts;
  std::vector<std::array<int, 3>> tris;
  std::vector<double> z; // per-vertex глубина
};

// Регулярная сетка (raster/heightfield) = один слой. Компактна: только z[] (row-major j*nx+i), без
// verts/tris — вьювер триангулирует на лету. Для дема/референса проще передавать/хранить, чем Surface.
// (Это ДИСПЛЕЙ/референс, не вход пайплайна — растр как первичная структура по-прежнему запрещён.)
struct Grid
{
  std::string name; // "группа/подпись"
  std::string stage;
  int nx = 0;
  int ny = 0;
  double x0 = 0;
  double y0 = 0;
  double dx = 0;
  double dy = 0;
  std::vector<double> z; // глубина в узлах, row-major (j*nx + i)
};

// Ориентир «лети сюда»: мировая точка фичи + радиус охвата. Камеру кадрирует вьювер (см. задачу 085).
struct Landmark
{
  std::string name;
  Vec3 at;
  double radius;
};

// Накопленная сцена прогона (passive data carrier). Детерминирована: фикс. порядок.
struct DebugScene
{
  std::vector<std::string> stages; // порядок появления (для таймлайна)
  std::vector<Landmark> landmarks;
  std::vector<Surface> surfaces;
  std::vector<Grid> grids;
  std::vector<Primitive> prims;
};

class StageScope;

// Абстрактный sink. Публичные add*-методы штампуют текущую стадию и форвардят в protected-хуки
// (NVI): подкласс переопределяет только record/noteStage.
class Probe
{
public:
  virtual ~Probe() = default;

  void addPoints(const std::vector<Vec3> &pts, const Attr &a);
  void addLine(const Vec3 &from, const Vec3 &to, const Attr &a);
  void addSegments(const std::vector<Vec3> &pts, const Attr &a); // pts парами -> отрезки (вайрфрейм)
  void addPolyline(const std::vector<Vec3> &pts, const Attr &a);
  void addArrow(const Vec3 &from, const Vec3 &to, const Attr &a);
  void addFaces(const std::vector<Vec3> &tris, const Attr &a); // tris.size() % 3 == 0
  void addLabel(const Vec3 &at, const Attr &a);                // текст в a.label
  void addSurface(Surface s); // одна именованная поверхность = один слой
  void addGrid(Grid g);       // регулярная сетка (raster) = один слой

  void landmark(std::string_view name, Vec3 at, double radius);
  [[nodiscard]] StageScope stage(std::string_view name); // RAII-скоуп текущей стадии

protected:
  virtual void record(const Primitive &p) = 0;
  virtual void record(const Landmark &l) = 0;
  virtual void record(const Surface &s) = 0;
  virtual void record(const Grid &g) = 0;
  virtual void noteStage(std::string_view name) = 0;

private:
  [[nodiscard]] Primitive stamp(Kind k, std::vector<Vec3> pts, const Attr &a) const;
  std::string stage_;
  friend class StageScope;
};

// RAII: на время жизни задаёт текущую стадию probe, восстанавливает прежнюю при разрушении.
class StageScope
{
public:
  ~StageScope();
  StageScope(const StageScope &) = delete;
  StageScope &operator=(const StageScope &) = delete;

private:
  StageScope(Probe &p, std::string prev);
  friend class Probe;
  Probe *probe_;
  std::string prev_;
};

// No-op дефолт: с ним пайплайн байт-идентичен прогону без probe.
class NullProbe final : public Probe
{
protected:
  void record(const Primitive &) override {}
  void record(const Landmark &) override {}
  void record(const Surface &) override {}
  void record(const Grid &) override {}
  void noteStage(std::string_view) override {}
};

// Копит примитивы/ориентиры в DebugScene для последующего экспорта.
class SceneProbe final : public Probe
{
public:
  [[nodiscard]] const DebugScene &scene() const { return scene_; }

protected:
  void record(const Primitive &p) override { scene_.prims.push_back(p); }
  void record(const Landmark &l) override { scene_.landmarks.push_back(l); }
  void record(const Surface &s) override { scene_.surfaces.push_back(s); }
  void record(const Grid &g) override { scene_.grids.push_back(g); }
  void noteStage(std::string_view name) override;

private:
  DebugScene scene_;
};

// Общий no-op probe для дефолтных аргументов (без состояния -> детерминирован, безопасно делить).
[[nodiscard]] Probe &nullProbe();

} // namespace leadline
