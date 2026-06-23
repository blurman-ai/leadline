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

// Поверхность: индексированный меш + per-vertex z-слои (выбираются тумблером) и скаляры, + per-face
// наклон/экспозиция. Пайплайн рисует поверхность ЧЕРЕЗ probe (085: всё через один канал) — вьювер её
// только отображает (тумблер наив/геоморф/тальвег, сечение, confidence — над пришедшими полями).
struct Surface
{
  std::string name;  // подпись слоя ("поверхность", "DDT")
  std::string stage; // стадия-источник
  std::vector<Vec2> verts;
  std::vector<std::array<int, 3>> tris;
  std::vector<double> zNaive; // per-vertex; zNaive==zGeo в исходных узлах (CONSISTENCY)
  std::vector<double> zGeo;
  std::vector<double> zThal;
  std::vector<double> conf;
  std::vector<double> slopeDeg;  // per-face (параллельно tris)
  std::vector<double> aspectDeg; // per-face; -1 = flat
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
  void addLine(Vec3 from, Vec3 to, const Attr &a);
  void addSegments(const std::vector<Vec3> &pts, const Attr &a); // pts парами -> отрезки (вайрфрейм)
  void addPolyline(const std::vector<Vec3> &pts, const Attr &a);
  void addArrow(Vec3 from, Vec3 to, const Attr &a);
  void addFaces(const std::vector<Vec3> &tris, const Attr &a); // tris.size() % 3 == 0
  void addLabel(Vec3 at, const Attr &a);                       // текст в a.label
  void addSurface(Surface s); // индексированный меш с z-слоями

  void landmark(std::string_view name, Vec3 at, double radius);
  [[nodiscard]] StageScope stage(std::string_view name); // RAII-скоуп текущей стадии

protected:
  virtual void record(const Primitive &p) = 0;
  virtual void record(const Landmark &l) = 0;
  virtual void record(const Surface &s) = 0;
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
  void noteStage(std::string_view name) override;

private:
  DebugScene scene_;
};

// Общий no-op probe для дефолтных аргументов (без состояния -> детерминирован, безопасно делить).
[[nodiscard]] Probe &nullProbe();

} // namespace leadline
