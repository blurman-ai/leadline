# THIRD PARTY

Внешний код и данные, их лицензии и зачем. Только пермиссивное; **без CGAL** (GPLv3 — viral,
ломает портфельную цель; CLAUDE.md §4). Запись добавляется в момент введения зависимости.

## Код

| Компонент | Версия | Лицензия | Зачем | Статус |
|-----------|--------|----------|-------|--------|
| `__int128` | — (компилятор GCC/Clang) | — (расширение компилятора) | точные orient2d/incircle | используется (предикаты) |
| собственный тест-харнес | — | — (наш код) | юнит-тесты без внешней зависимости | используется (см. DECISIONS) |
| `rasterio` (+ GDAL в wheel) | BSD / MIT-X11 (permissive) | чтение реального DTM (GeoTIFF) на ingest-границе (Python) | используется (`tools/ingest_dtm.py`, M2) |
| `pyogrio` (+ GDAL/OGR в wheel) | MIT (permissive) | чтение NOAA ENC (S-57) на ingest-границе | используется (`tools/ingest_s57.py`, M2) |
| `shapely` | BSD-3 (permissive) | декодирование WKB-геометрии S-57 в ingest-конвертере | используется (`tools/ingest_s57.py`, M2) |
| `numpy` + `matplotlib` | BSD / PSF-style (permissive) | рендер гейтов (Python, только графика) | используется (`tools/render_*.py`) |
| `plotly` | MIT (permissive) | интерактивный (zoom/pan) просмотр TIN → self-contained HTML | используется (`tools/view_triangulation.py`) |
| `three.js` r160 | MIT (permissive) | 3D-сцена интерактивного вьювера (`/view`) | используется (вендорен `tools/viewer/vendor/three.module.js`, задача 052) |
| `three.js` OrbitControls r160 | MIT (permissive) | орбита/зум мышкой во вьювере | используется (вендорен `tools/viewer/vendor/OrbitControls.js`, задача 052) |

### Планируется (ещё не введено)

| Компонент | Лицензия | Зачем | Когда |
|-----------|----------|-------|-------|
| boost::multiprecision | Boost License (permissive) | big-int для incircle, если диапазон превысит 2^30 | future (если понадобится) |
| Triangle (Shewchuk) или своя CDT | — / наш код | constrained Delaunay | Стадия 2 |
| Shewchuk `predicates.c` | public domain | альтернатива `__int128` для предикатов | при необходимости |

Решение «брать/не брать» по каждой — через DECISIONS.md с публичным источником.

## Данные

Все наборы — публичные, бесплатные; источники, доступ и лицензии — в
[docs/DATA_SOURCES.md](docs/DATA_SOURCES.md).

| Набор | Лицензия | Где |
|-------|----------|-----|
| EMODnet Bathymetry | свободно, требуется атрибуция | плотный DTM (truth), M2 |
| GEBCO 2024 | свободно, требуется атрибуция | глобальный фолбэк |
| NOAA ENC (S-57) | public domain | реальные DEPARE/контуры/соундинги, M2 |
| Marine Cadastre AIS | public domain | routing-демо, Стадия 5 |
