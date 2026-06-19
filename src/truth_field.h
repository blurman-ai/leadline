#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "seabed.h"

namespace leadline
{

// Георефералка регулярной сетки поля (passive data carrier). Узел (i, j) -> мировая точка
// (x0 + i*dx, y0 + j*dy).
struct GridSpec
{
  int nx = 0;
  int ny = 0;
  double x0 = 0.0;
  double y0 = 0.0;
  double dx = 1.0;
  double dy = 1.0;
};

// Плотное поле глубин — ТОЛЬКО ground truth (BRIEF §1, §4), не вход пайплайна. Значения
// row-major по j, затем i.
class TruthField
{
public:
  explicit TruthField(const GridSpec &spec);

  [[nodiscard]] int nx() const { return spec_.nx; }
  [[nodiscard]] int ny() const { return spec_.ny; }
  [[nodiscard]] double dx() const { return spec_.dx; }
  [[nodiscard]] double dy() const { return spec_.dy; }
  [[nodiscard]] double worldX(int i) const { return spec_.x0 + i * spec_.dx; }
  [[nodiscard]] double worldY(int j) const { return spec_.y0 + j * spec_.dy; }
  [[nodiscard]] const GridSpec &spec() const { return spec_; }

  [[nodiscard]] double at(int i, int j) const { return values_[index(i, j)]; }
  void set(int i, int j, double v) { values_[index(i, j)] = v; }

  // Текстовый grid-формат: строка "nx ny x0 y0 dx dy", затем ny строк по nx значений.
  void writeText(const std::string &path) const;

  // Прочитать поле из того же формата (для реального DTM, конвертированного на ingest-границе).
  static TruthField readText(const std::string &path);

private:
  [[nodiscard]] std::size_t index(int i, int j) const { return static_cast<std::size_t>(j) * spec_.nx + i; }

  GridSpec spec_;
  std::vector<double> values_;
};

// Сэмплировать аналитическое дно на сетку spec (truth).
TruthField sampleSeabed(const SeabedParams &p, const GridSpec &spec);

} // namespace leadline
