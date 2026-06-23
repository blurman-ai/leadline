#pragma once

#include "cdt_input.h"
#include "point.h"

namespace leadline
{

// Хук вставки вершины (085/040): РАЗДЕЛЯЕТ вычисление и вставку. Оператор апскейла решает, КУДА
// вставить точку и с какой глубиной (вычисление), и зовёт insert() — а РЕАЛИЗАЦИЯ решает, что с ней
// сделать: только добавить в набор узлов или ещё и нарисовать в probe. Оператор про probe не знает —
// инструментация подключается снаружи, через сменный sink (ноль копипаста в операторах).
class InsertSink
{
public:
  virtual ~InsertSink() = default;
  virtual int insert(const Point &p, double depth) = 0; // -> индекс нового узла
  // Растущий набор узлов (для пересборки TIN между проходами оператора).
  [[nodiscard]] virtual CdtInput &io() = 0;
  [[nodiscard]] virtual const CdtInput &io() const = 0;
};

// База: дописывает Steiner-узел в CdtInput (координата + глубина; wallNode=false — Steiner не на стене).
// io() даёт растущий набор для пересборки TIN между проходами. Оригиналы immutable (только append).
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
