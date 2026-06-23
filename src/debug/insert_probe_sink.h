#pragma once

#include <string>
#include <utility>
#include <vector>

#include "debug/probe.h"
#include "interpolate/insert_sink.h"
#include "quantizer.h"

namespace leadline
{

// Хук вставки → probe (085): кладёт Steiner-узел в набор (как InputSink) И рисует его точкой в probe
// своим слоем. Оператор апскейла зовёт insert() и про probe не знает — инструментация снаружи.
// Точки батчатся и эмитятся одним примитивом при разрушении (детерминизм/компактность).
class ProbeInsertSink : public InputSink
{
public:
  ProbeInsertSink(CdtInput &io, const Quantizer &quant, Probe &probe, std::string layer, std::string color)
      : InputSink(io), quant_(quant), probe_(probe), layer_(std::move(layer)), color_(std::move(color))
  {
  }

  ~ProbeInsertSink() override
  {
    if (!pts_.empty())
    {
      probe_.addPoints(pts_, Attr{layer_, color_, 4, ""});
    }
  }

  ProbeInsertSink(const ProbeInsertSink &) = delete;
  ProbeInsertSink &operator=(const ProbeInsertSink &) = delete;

  int insert(const Point &p, double depth) override
  {
    const int id = InputSink::insert(p, depth);                              // вставка в набор узлов
    pts_.push_back(Vec3{quant_.toWorldX(p.x), quant_.toWorldY(p.y), depth}); // + хук в probe (батч)
    return id;
  }

private:
  const Quantizer &quant_;
  Probe &probe_;
  std::string layer_;
  std::string color_;
  std::vector<Vec3> pts_;
};

} // namespace leadline
