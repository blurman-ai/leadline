#pragma once

#include <cstdint>

#include "point.h"

namespace leadline
{

// Перевод мировых координат (double) на целочисленную сетку и обратно с фиксированным
// масштабом и началом отсчёта. Точка, уже лежащая на сетке, проходит grid -> world -> grid
// без потерь. Оригиналы чарта (уже целочисленные) НЕ переоквантовываются (BRIEF §1, §2).
class Quantizer
{
public:
  // scale   -- единиц сетки на единицу мира (напр. 1000 -> мм-сетка при метрах);
  // originX/Y -- мировые координаты, отображаемые в (0, 0) сетки.
  Quantizer(double scale, double originX, double originY);

  [[nodiscard]] Point toGrid(double worldX, double worldY) const;
  [[nodiscard]] double toWorldX(std::int64_t gridX) const;
  [[nodiscard]] double toWorldY(std::int64_t gridY) const;

  [[nodiscard]] double scale() const { return scale_; }
  [[nodiscard]] double originX() const { return originX_; }
  [[nodiscard]] double originY() const { return originY_; }

private:
  double scale_;
  double originX_;
  double originY_;
};

} // namespace leadline
