#pragma once

#include <string>
#include <vector>

#include "export/viewer_data.h"
#include "stage4.h"

namespace leadline
{

// Записать `window.<varName> = {...};` (валидный JSON внутри JS-обёртки) для viewer.html. JS-обёртка,
// а не .json: браузер блокирует fetch с file://, а <script> грузится напрямую. varName позволяет
// положить несколько датасетов в один файл (baseline + DDT для тумблера); append=true дописывает в
// конец (не перетирает). Чистая сериализация ViewerData. Детерминирована.
void writeViewerJs(const ViewerData &data, const std::string &path,
                   const char *varName = "LEADLINE_VIEWER_DATA", bool append = false);

// Golden-изобаты на display-меше через продакшн face-marching (contourLevel) — эталон паритета
// для JS-сечения. Для каждого уровня — отрезки обеих поверхностей (naive/geomorph) в мире.
void writeSectionGolden(const Stage4Mesh &mesh, const ViewerData &data, const std::vector<double> &levels,
                        const std::string &path);

} // namespace leadline
