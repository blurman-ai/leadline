#pragma once

#include <string>

#include "debug/probe.h"

namespace leadline
{

// Сериализует DebugScene (085) в JS-файл: window.LEADLINE_PROBE={...}, рядом с viewer_data.js.
// Слои группируются по имени (порядок первого появления -> детерминизм); координаты мировые
// (probe не округляет — оригиналы exact). Вьювер строит дерево слоёв из этого автоматически.
void writeProbeJs(const DebugScene &scene, const std::string &path);

// Тот же формат, но с произвольным LHS присваивания (галерея 106: одна сцена на карту в
// window.LEADLINE_GALLERY["<cell>"]). Старый 2-арг путь делегирует сюда -> вывод байт-идентичен.
void writeProbeJs(const DebugScene &scene, const std::string &path, const std::string &assignLhs);

} // namespace leadline
