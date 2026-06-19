#pragma once

#include <vector>

#include "point.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Промер глубины: позиция на целочисленной сетке + значение глубины. Immutable оригинал чарта.
struct Sounding
{
  Point pos;
  double depth = 0.0;
};

// Сэмплировать редкие соундинги из truth по регулярной подсетке (каждый step-й узел).
// Детерминировано (без RNG). Позиции квантизованы на целочисленную сетку через quant.
std::vector<Sounding> sampleSoundings(const TruthField &field, int step, const Quantizer &quant);

} // namespace leadline
