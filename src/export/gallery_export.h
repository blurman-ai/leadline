#pragma once

#include <string>
#include <vector>

namespace leadline
{

// Экспорт галереи (106): по каждому чарту — probe-сцена (источник + TIN + классификатор/uncertain) в
// outDir/gallery/<cell>.js (window.LEADLINE_GALLERY["<cell>"]) + golden вертикального профиля
// outDir/gallery/<cell>.section.txt; общий outDir/manifest.js со списком собранных карт. Карты, которые
// не читаются или дают < minFaces граней, ПРОПУСКАЮТСЯ (лог в stdout). Детерминировано (фикс. порядок,
// мировые координаты, оригиналы exact). Возвращает число реально экспортированных карт.
int exportGallery(const std::vector<std::string> &chartPaths, const std::string &outDir, int minFaces = 50);

} // namespace leadline
