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
