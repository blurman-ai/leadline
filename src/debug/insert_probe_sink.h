#pragma once

#include <string>
#include <utility>
#include <vector>

#include "debug/probe.h"
#include "interpolate/insert_sink.h"
#include "quantizer.h"

namespace leadline
{

// Insert hook → probe (085): places Steiner node into set (as InputSink) AND draws it as point in probe
// in its own layer. Upscale operator calls insert() and knows nothing of probe — instrumentation is external.
// Points are batched and emitted as one primitive on destruction (determinism/compactness).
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
    const int id = InputSink::insert(p, depth);                              // insert into node set
    pts_.push_back(Vec3{quant_.toWorldX(p.x), quant_.toWorldY(p.y), depth}); // + hook to probe (batch)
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
