# Справочные источники по тальвегам / русловым сетям (Стадия 4)

Свободно доступные публичные работы по извлечению тальвегов, русел и линий долин — подбор под
clean-room (CLAUDE.md §1: метод без публичного источника не берём) и под снятие пэйволл-стоп-точек
из задач Стадии 4 и `docs/GEOMORPHOLOGY_METHODS.md` §6, §13.

## Политика хранения (важно для портфельного репо)

- **В git коммитим только PDF с пермиссивной лицензией (CC-BY)** — её условия прямо разрешают
  перераспространение при атрибуции. Такие лежат здесь, в `docs/refs/`.
- **Free-to-read, но НЕ CC-BY** (авторские самоархивные копии, институциональные репозитории):
  читать можно, перераспространять в репо — нельзя. Скачаны в **`data/refs/` (gitignored)** —
  доступны локально для чтения, в историю репо не попадают. Здесь приведены только цитата + URL.
- Если домен заблокирован/ссылка протухла — все идентифицируются по DOI.

## Источники

| Файл / где | Работа | Тема | Лицензия | URL |
|---|---|---|---|---|
| `docs/refs/Thommeret-Bailly-Puech-2010_…_HESS.pdf` **(в git)** | Thommeret N., Bailly J.-S., Puech C. (2010). Extraction of thalweg networks from DTMs: application to badlands. *HESS* 14, 1527–1536. DOI:10.5194/hess-14-1527-2010 | Извлечение тальвегов из DTM: комбинация морфо-индексов (plan curvature / convergence index) с алгоритмом стока; тальвег только там, где DTM даёт значимую вогнутость | **CC-BY** (Copernicus) ✓ | https://hess.copernicus.org/articles/14/1527/2010/hess-14-1527-2010.pdf |
| `data/refs/Moretti-Orlandini-2023_…_JGR-EarthSurface.pdf` *(gitignored)* | Moretti G., Orlandini S. (2023). Thalweg and Ridge Network Extraction From Unaltered Topographic Data as a Basis for Terrain Partitioning. *JGR: Earth Surface* 128, e2022JF006943. DOI:10.1029/2022JF006943 | Алгоритм **LANDMARK**: тальвеги/гребни напрямую из неизменённых данных, ridge/saddle-точки, «average rejunction length» | **закрытая** у издателя (HTTP 402); free PDF — авторский самоархив unimore | https://idrologia.unimore.it/orlandini/web-archive/papers/JGR-Earth-Surface-2023.pdf |
| `data/refs/Passalacqua-etal-2010_GeoNet…_JGR.pdf` *(gitignored)* | Passalacqua P., Do Trung T., Foufoula-Georgiou E., Sapiro G., Dietrich W.E. (2010). A geometric framework for channel network extraction from lidar: Nonlinear diffusion and geodesic paths. *JGR: Earth Surface* 115, F01002. DOI:10.1029/2009JF001254 | Каналы как геодезические «минимального усилия» по accumulation+contour curvature (основа GeoNet) | free-to-read (репозиторий UMN); не CC-BY | https://conservancy.umn.edu/server/api/core/bitstreams/25a78eac-fa6a-4c6c-8518-f08615f72bea/content |
| `data/refs/Orlandini-etal-2003_D8-LTD…_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G., Franchini M., Aldighieri B., Testa B. (2003). Path-based methods for the determination of nondispersive drainage directions in grid-based DEMs. *WRR* 39(6), 1144. DOI:10.1029/2002WR001639 | D8-LTD: недисперсные направления стока вдоль slope-lines (база тальвег-трассировки без зубцов) | free-to-read (самоархив unimore); не CC-BY | http://idrologia.unimore.it/orlandini/web-archive/papers/2002WR001639.pdf |
| `data/refs/Orlandini-Moretti-2009_surface-flow-paths-D8LTD_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G. (2009). Determination of surface flow paths from gridded elevation data. *WRR* 45, W03417. DOI:10.1029/2008WR007099 | Применение D8-LTD к путям поверхностного стока | free-to-read (самоархив unimore); не CC-BY | https://idrologia.unimore.it/orlandini/web-archive/gidded%20data%20analysis/2008WR007099.pdf |

## Что это снимает / поправляет

- **Пэйволл-стоп-точка задачи 028 и досье §6/§13 — снята фактически:** свободный PDF
  Moretti–Orlandini 2023 получен, термины LANDMARK («average rejunction length» и пр.) и точное
  определение тальвега теперь можно сверить по тексту (`data/refs/…2023….pdf`).
- **Поправка к досье (clean-room):** в досье (§6, задача 028) работа 2023 помечена «(CC-BY)» — это
  **неверно**: у издателя (AGU/Wiley) она закрыта (HTTP 402). Свободна только авторская
  самоархивная копия. Поэтому в git её НЕ кладём; цитировать по DOI + URL самоархива.
- **Полностью свободная (CC-BY) альтернатива по тальвегам — Thommeret 2010 (HESS):** её можно
  цитировать и перераспространять без оговорок; хороший «безопасный» первоисточник метода
  curvature+accumulation для извлечения тальвегов.

## Атрибуция

Thommeret et al. 2010 — © Authors, CC-BY 3.0 (Copernicus/EGU). Остальные — © правообладатели
(AGU/Wiley и др.), приведены для добросовестного научного использования; в репозиторий не включены.

## Agent geometry validation / CAD-loop references (#100/#103)

Материалы для задач 100/103: агентная проверка геометрии, которую строит код; closed-loop validation;
разделение “программа снимает факты / агент судит”; mesh-quality sanity checks.

| Где | Работа | Тема | Лицензия / хранение | URL |
|---|---|---|---|---|
| URL only | Barkley J., Loghmani R., Farimani A.B. (2026). **CADSmith: Multi-Agent CAD Generation with Programmatic Geometric Validation**. arXiv:2603.26512 | Близкий аналог архитектуры: LLM генерирует CAD-код, отдельный validation loop меряет геометрию через CAD kernel и возвращает feedback. Подтверждает принцип “programmatic measurements, not just visual plausibility” | arXiv free-to-read; PDF не включён в repo | https://arxiv.org/abs/2603.26512 |
| URL only | Hu T. et al. (2026). **IterCAD: An Iterative Multimodal Agent for Visually-Grounded CAD Generation and Editing**. arXiv:2606.13368 | Agent-environment loop для CAD: действие → executable CAD sandbox → compile/visual feedback → новая итерация | arXiv free-to-read; PDF не включён в repo | https://arxiv.org/html/2606.13368v1 |
| URL only | Guan Y. et al. (2025). **CAD-Coder: Text-to-CAD Generation with Chain-of-Thought and Geometric Reward**. arXiv:2505.19713 | Пример оценки CAD/geometry-code генерации через геометрические rewards/validation, а не только синтаксис | arXiv free-to-read; PDF не включён в repo | https://arxiv.org/abs/2505.19713 |
| URL only | CGAL Polygon Mesh Processing — user manual / repair predicates | Разделение combinatorial/geometric defects: degenerate faces, non-manifoldness, needle triangles. Для #100/#103 важно как подтверждение split: smoke-check отдельно, sliver/needle quality отдельно | Online docs | https://doc.cgal.org/latest/Polygon_mesh_processing/index.html |
| URL only | CGAL Polygon Mesh Processing — shape predicates / repairing group | `is_degenerate_triangle_face`, `is_needle_triangle_face`, degenerate edges/faces. Полезно для sliver-gap: `orient2d != 0` не равен “mesh quality ok” | Online docs | https://doc.cgal.org/5.2/Polygon_mesh_processing/group__PMP__repairing__grp.html |
| URL only | CGAL Polygon Mesh Repair — non-manifold vertices / repair tools | Reference по тому, какие дефекты считаются базовой валидностью mesh, а какие требуют repair/quality слоя | Online docs | https://doc.cgal.org/latest/PMP_Mesh_repair/index.html |
| URL only | Shewchuk J.R. **Triangle: A Two-Dimensional Quality Mesh Generator and Delaunay Triangulator** | Классический источник по constrained Delaunay и quality triangulation; “нет малых/больших углов” — отдельная mesh-quality цель, не то же самое, что отсутствие точной коллинеарности | Project page / docs | https://www.cs.cmu.edu/~quake/triangle.html |
| URL only | Stimpson C.J., Ernst C.D., Knupp P., Pébay P.P., Thompson D. (2007). **The Verdict Geometric Quality Library** (SAND2007-1751) | Публичные формулы triangle-quality: `minimum angle`, `edge ratio` (макс/мин ребро), `radius ratio` (circumradius/inradius), `aspect ratio`, с диапазонами и best/worst. Citable основа для per-patch mesh-quality сигнала #103 (нужен по CLAUDE.md §1) | Sandia report, free PDF | https://coreform.com/papers/verdict_quality_library.pdf |
| URL only | Sorgente T. et al. (2023). **A Survey of Indicators for Mesh Quality Assessment**. *Computer Graphics Forum* 42(2). DOI:10.1111/cgf.14779 | Обзор индикаторов качества меша — помогает выбрать МИНИМАЛЬНЫЙ набор (min-angle + edge-ratio покрывают sliver/needle) и не тащить лишние (scaled-Jacobian/condition/distortion — overkill для 2D) | Wiley, free-to-read обзор | https://onlinelibrary.wiley.com/doi/10.1111/cgf.14779 |

**Вывод для leadline.** #100/#103 должны оставаться closed-loop validation tools: код экспортирует
измеримые факты (`z`, `diff`, сечения, нормали, двугранные углы, component/meta), а агент/автор судит
о форме. Sliver/needle/min-angle — отдельный quality-сигнал рядом со smoke-check, а не часть
авто-классификатора формы.
