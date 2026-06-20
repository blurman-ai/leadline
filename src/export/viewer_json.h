#pragma once

#include <string>
#include <vector>

#include "export/viewer_data.h"
#include "stage4.h"

namespace leadline
{

// Записать `window.LEADLINE_VIEWER_DATA = {...};` (валидный JSON внутри JS-обёртки) для
// viewer.html. JS-обёртка, а не .json: браузер блокирует fetch с file://, а <script> грузится
// напрямую двойным кликом. Чистая сериализация ViewerData. Детерминирована.
void writeViewerJs(const ViewerData &data, const std::string &path);

// Golden-изобаты на display-меше через продакшн face-marching (contourLevel) — эталон паритета
// для JS-сечения. Для каждого уровня — отрезки обеих поверхностей (naive/geomorph) в мире.
void writeSectionGolden(const Stage4Mesh &mesh, const ViewerData &data, const std::vector<double> &levels,
                        const std::string &path);

} // namespace leadline
