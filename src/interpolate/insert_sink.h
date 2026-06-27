#pragma once

#include "cdt_input.h"
#include "point.h"

namespace leadline
{

// Vertex insertion hook (085/040): SEPARATES computation and insertion. Upscale operator decides WHERE
// to insert point and at what depth (computation), and calls insert() — IMPLEMENTATION decides what to do:
// only add to node set or also render in probe. Operator knows nothing of probe —
// instrumentation plugged externally via swappable sink (zero boilerplate in operators).
class InsertSink
{
public:
  virtual ~InsertSink() = default;
  virtual int insert(const Point &p, double depth) = 0; // -> new node index
  // Growing set of nodes (for TIN rebuild between operator passes).
  [[nodiscard]] virtual CdtInput &io() = 0;
  [[nodiscard]] virtual const CdtInput &io() const = 0;
};

// Base: appends Steiner node to CdtInput (coordinate + depth; wallNode=false — Steiner not on wall).
// io() gives growing set for TIN rebuild between passes. Originals immutable (append-only).
class InputSink : public InsertSink
{
public:
  explicit InputSink(CdtInput &io) : io_(io) {}

  int insert(const Point &p, double depth) override
  {
    const int id = static_cast<int>(io_.nodes.size());
    io_.nodes.push_back(p);
    io_.depth.push_back(depth);
    io_.wallNode.push_back(false);
    return id;
  }

  [[nodiscard]] CdtInput &io() { return io_; }
  [[nodiscard]] const CdtInput &io() const { return io_; }

private:
  CdtInput &io_;
};

} // namespace leadline
