#pragma once

#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Кандидат банки/ямы по «плоской грани»: 3 вершины РАВНОГО уровня (один контур) → через грань изобата
// не идёт = ложное плато (Ware 1998 + правило замкнутого контура, Wood 1996). Знак — по окружению:
// isBank=окружение ГЛУБЖЕ уровня (плато — локальная мель/банка); иначе — яма. amp — грубая амплитуда
// |средняя глубина окружения − уровень| (точная — из соундингов внутри петли, следующий шаг 042 C/D).
struct FlatFeature
{
  int face = -1;
  double level = 0.0;
  bool isBank = false;
  double amp = 0.0;
};

// Найти плоские грани и классифицировать банка/яма по средней глубине соседних апексов (детерминирован,
// обход по индексам граней). Через стену/constrained окружение не учитываем (барьер). z сравниваются
// ТОЧНО (целочисленная сетка/уровни контуров), не epsilon.
[[nodiscard]] std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel);

} // namespace leadline
