#pragma once

#include <cstdint>
#include <vector>

#include "point.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Роль соундинга (095): картографическое наблюдение vs техническая опора триангуляции.
// CDT использует оба типа как узлы; geomorph/CV/метрики, где точка трактуется как НАБЛЮДЕНИЕ,
// должны игнорировать NeatlineSupport (это опора для открытой триангуляции, не отметка глубины).
enum class SoundingRole : std::uint8_t
{
  Cartographic, // картографическая отметка глубины (ямы/банки/тальвег) — реальный вход
  NeatlineSupport // опора по кромке поля для невырожденной триангуляции, НЕ наблюдение
};

// Промер глубины: позиция на целочисленной сетке + значение глубины. Immutable оригинал чарта.
struct Sounding
{
  Point pos;
  double depth = 0.0;
  SoundingRole role = SoundingRole::Cartographic;
};

// Сэмплировать редкие соундинги из truth по регулярной подсетке (каждый step-й узел).
// Детерминировано (без RNG). Позиции квантизованы на целочисленную сетку через quant.
std::vector<Sounding> sampleSoundings(const TruthField &field, int step, const Quantizer &quant);

} // namespace leadline
