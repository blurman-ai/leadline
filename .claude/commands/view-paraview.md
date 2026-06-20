Собрать, экспортировать .vtk-набор и открыть ParaView «сразу».

No arguments. Запускать как `/view-paraview`.

Чистая визуализация (backlog задача 050): экспорт уже посчитанных поверхностей в
legacy-ASCII `.vtk`; динамическое сечение/орбита/Warp — встроенные фильтры ParaView.

## Что делает

```
scripts/view_paraview.sh
```

Скрипт: (1) собирает `build/debug`, (2) `leadline vtk-export build/viewer_vtk` →
`tin_surface.vtk` (поверхность + скаляры `z_naive`/`z_geomorph`/`confidence` на одной
сетке), `tin_edges.vtk` (рёбра CDT с `edge_type`), `truth.vtk`, `sparse.vtk`,
(3) открывает ParaView на наборе (если `paraview` на PATH; иначе печатает путь и команду).

Запускай в фоне (`run_in_background`) — ParaView не завершается. Если ParaView не
установлен, скрипт печатает путь к `.vtk` и подсказку; передай это пользователю.

## Что сделать в ParaView (гейт задачи 050)

- **Сечение:** выдели `tin_surface.vtk` → `Filters → Contour` → Contour By `z_naive`,
  тащи Isosurfaces (ползунок уровня L). Или `Filters → Slice`, ось Z, тащи Origin.
- **3D-рельеф:** `Warp By Scalar` по `z_naive`; переключение наив↔геоморф = смена Scalars на `z_geomorph`.
- **Подсветка:** `tin_edges.vtk` → Threshold по `edge_type` (1 constrained, 2 стены).

Подробная пошаговая инструкция: [docs/VIEWER_PARAVIEW.md](../../docs/VIEWER_PARAVIEW.md).

Браузерный вариант (постоянный three.js-инструмент) — `/view`.