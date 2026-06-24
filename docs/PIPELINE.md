# PIPELINE.md — как устроен leadline и что конкретно проверяется (as-built vs BRIEF)

_Снимок «как оно сейчас на самом деле», 2026-06-24._ Источник истины по сделанному — `git` +
[TIMELOG.md](../TIMELOG.md); по scope — [BRIEF.md](../BRIEF.md) §6 и [ROADMAP.md](ROADMAP.md);
методы Стадии 4 — [GEOMORPHOLOGY_METHODS.md](GEOMORPHOLOGY_METHODS.md). Эта дока описывает **что
происходит в коде** и **чем это отличается от BRIEF**. Где дока и BRIEF расходятся — BRIEF
авторитетнее по замыслу, эта дока честнее по факту.

---

## 0. Идея и инвариантная философия

leadline берёт **разреженный векторный чарт** (контуры + соундинги + DEPARE + стены) и строит
advisory-реконструкцию между charted-контурами, **никогда не противореча источнику**. Поверхность —
**только TIN** (нерегулярная триангуляция Делоне с ограничениями); растровой сетки в пайплайне нет
(плотный DTM — только held-out правда для валидации).

Главный pivot Стадии 4: старый тезис «геоморф обязан побить P1 по RMSE» снят. P1 на constrained
Delaunay TIN оказался сильным baseline, а многие сглаживающие/аппроксимирующие операторы ухудшали
held-out RMSE. Product v1 теперь формулируется как **chart-preserving advisory layer**:
C1/display surface + confidence + morphology/probe layers + честная per-region validation.

Поэтому в коде и документации есть два разных пути:
- **Product path:** sparse chart → CDT/DCEL/walls → P1 baseline → C1/display surface (сейчас
  Clough-Tocher с tension) → confidence → viewer/probe/VTK export → validation.
- **Experiment path:** MLS/TangentBlend, DDT, sliver/off-center refinement, skeleton/thalweg, Hormann,
  error-driven placement, feature-labeling. Эти модули не становятся product default без отдельного
  решения, теста и visual gate.

Два правила, которые держат весь проект (CLAUDE.md, BRIEF §6/§7):
- **«Не видно — не сделано»:** стадия не существует без гейт-картинки в `gates/`.
- **«Не проверено — не сделано»:** стадия не существует без инвариант-теста.

Геометрия **точная**: предикаты `orient2d`/`inCircle` в `__int128`, без float-эпсилонов. Новые
вершины кладутся строго внутри грани / на ограниченное ребро → построенных точек пересечения нет,
снэп не нужен.

---

## 1. Сквозной поток данных

```
                          ┌─ held-out truth DTM (только для валидации, НЕ вход) ─┐
                          ▼                                                       ▼
 seabed/truth_field ─► contour_extract + sounding_sample ─► chart (SparseChart)   validate/
   (аналитика ИЛИ          (marching squares,                  = ВХОД пайплайна    error_metrics
    реальный DTM)           редкая выборка)                          │            (RMSE по регионам)
                                                                     ▼                  ▲
                                          cdt_input ─► cdt (constrained Delaunay) ─► dcel
                                          (дедуп узлов,   (Bowyer–Watson + Anglada)  (half-edge,
                                           wall-флаги)            │                   wall-барьер)
                                                                  ▼                        │
                                                            tin_field (P1 глубина) ────────┤
                                                                  │                        ▼
                                  interpolate/sample (P1 baryDepth) ─► contour_tin ─► .iso (Стадия 3)
                                                                  │   (face-marching)
                                                                  ▼
                          geomorph/{slope,confidence,features} + interpolate/{clough_tocher,aniso,...}
                                              (Стадия 4 product+experiments, см. §6)
```

Соответствие модулям BRIEF §5: `ingest` у нас разбит на 5 файлов (seabed/truth_field/
contour_extract/sounding_sample/chart); `walls` не отдельный модуль — wall-семантика живёт в
`cdt_input` (флаг) + `dcel` (барьер смежности); `routing` ещё не существует. Подробнее — §6.

---

## 2. Стадия 0 — фундамент (ГОТОВ)

**Что делает.** Целочисленная геометрия и точные предикаты — техническая основа всего.

| Модуль | Что |
|---|---|
| `point.h` | `Point{int64_t x,y}` на целочисленной сетке; точное равенство |
| `grid.h` | `kGridMax = 2^29` — граница, при которой детерминанты orient2d/inCircle влезают в `__int128` |
| `predicates.{h,cpp}` | `orient2d(a,b,c)`, `inCircle(a,b,c,d)` — точный знак в `__int128`, `sign128` |
| `quantizer.{h,cpp}` | world ↔ grid (`toGrid`/`toWorldX/Y`), фикс. scale+origin |
| `seabed.{h,cpp}` | `seabedDepth(x,y)` — аналитическое дно (склон + канал + банка + стена), только правда |
| `truth_field.{h,cpp}` | `TruthField` (плотная сетка глубин) + `sampleSeabed`, текстовый I/O — только правда |

**Что проверяется.** `predicates_test`: orient2d даёт верный знак там, где `double` округляет в 0;
`inCircle` точен у со-окружностных и на масштабе ~2^29 (различает inside/on/outside на ±1).
`geometry_test`: round-trip world→grid→world без потерь. `seabed_test`: канал глубже флангов,
банка мельче, стена — разрыв > 0.5·step; детерминизм.

**vs BRIEF.** §2 (exact predicates) — выполнено и сверх: own `__int128` вместо Shewchuk
`predicates.c`. §1 (truth только для валидации) — соблюдено.

---

## 3. Стадия 1 — ingest / sparse-source (ЗАКРЫТА: M1 аналитика + M2 реальные данные)

**Что делает.** Из плотной правды строит **разреженный вход** на целочисленной сетке.

| Модуль | Что |
|---|---|
| `contour_extract.{h,cpp}` | marching squares по truth-полю → `Contour{level, segments}`; вершины квантованы, immutable; сёдла (cases 5/10) зафиксированы |
| `sounding_sample.{h,cpp}` | редкая выборка `Sounding{pos,depth}` каждые `step` узлов |
| `chart.{h,cpp}` | сборка `SparseChart{contours, soundings, depare, walls}` (= **вход пайплайна**) + текстовый read/write |

**CLI.** `stage1 <outdir>` (аналитика → truth.grid + sparse.chart, уровни {10,15,20}, DEPARE
10–20, стена); `stage1-grid <in.grid> <out.chart>` (реальный DTM, уровни/DEPARE из диапазона глубин);
`gen-seabed <out.grid>`. Реальный ingest — Python на границе: `tools/ingest_dtm.py` (EMODnet,
rasterio), `tools/ingest_s57.py` (NOAA ENC S-57, pyogrio+shapely).

**Гейты.** `gates/stage1_sparse_over_truth.png` (M1), `gates/stage1_real_sparse_over_truth.png` +
`gates/real_enc_chart_us5ny1cm.png` (M2).

**Что проверяется.** `chart_test`: round-trip сохраняет уровни/эндпоинты/позиции/глубины с нулевым
отклонением; все вершины в пределах сетки. `contour_test`: изобата рампы z=x на уровне L — вертикаль
x=L; уровень вне диапазона пуст. `sounding_test`: счётчик субсетки верен, глубина = правде,
детерминизм. `real_ingest_test`: реальный EMODnet и реальный ENC проходят тот же пайплайн и
round-trip-ятся точно.

**vs BRIEF.** §6 Стадия 1 — выполнено полностью (один чарт, без пересечений). §4 «sparse-source
trick» (плотный DTM → грубые контуры + соундинги, правду в сторону) — реализовано.

---

## 4. Стадия 2 — CDT + стены + DCEL (ЗАКРЫТА, гейт принят)

**Что делает.** Строит **депт-несущий TIN**: контуры/коастлайны/стены становятся рёбрами сетки,
оригиналы immutable, через стену смежность разорвана.

| Модуль | Что |
|---|---|
| `cdt.{h,cpp}` | `delaunay` (Bowyer–Watson, super-triangle + удаление); `delaunayConstrained` (Anglada: вставка ограничения ре-триангуляцией псевдополигона; split на коллинеарных; **пересекающиеся ограничения отвергаются**, не снапаются) |
| `cdt_input.{h,cpp}` | `cdtInputFromChart` — узлы (дедуп по точной координате), per-node depth, wall-флаги, constraints; `resolveWallNodeDepth` — глубина wall-узла = ближайший non-wall сосед в one-ring (детерминированно) |
| `dcel.{h,cpp}` | `buildDcel` (half-edge: twin/next/face); `neighborFace` = −1 через wall/границу — **барьер** |
| `tin_field.{h,cpp}` | `TinField{ct, depth}` + `faceDepths(face)` — депт-несущая поверхность |

**CLI.** `cdt <chart> <out.tin>` (CDT + `.tin` v2 для просмотра constrained mesh);
`triangulate <chart> <out.tin>` (неограниченная Делоне). Важно: product-команды, которые строят
depth surface (`densify`, Stage 4/viewer paths), перед интерполяцией делают `resolveWallNodeDepth`;
сырой `cdt`-export сам wall-depth не резолвит и не должен считаться финальной depth surface.

**Гейты.** `gates/stage2_cdt_analytic.png`, `gates/stage2_cdt_enc_us5ny1cm.png`.

**Что проверяется.** `cdt_test`: Делоне CCW + inCircle-свойство (вкл. 4×4 со-окружностный стресс);
ограничение-существующее ребро помечается без перестройки; пересекающее — вставляется по Anglada;
**пересекающиеся ограничения бросают исключение**; детерминизм индексов. `dcel_test`:
twin(twin)==he, цикл next=3, Эйлер V−E+F=2, **wall блокирует neighborFace**. `stage2_invariants_test`:
на реальном ENC — все constraints присутствуют рёбрами, оригиналы точно, **ни одно ребро не
пересекает стену**. `cdt_input_test`: дедуп общей вершины, wall-флаги, перенос глубин.

**vs BRIEF.** §6 Стадия 2 — выполнено. Отклонение по замыслу: own CDT (Anglada) вместо Triangle;
стены не как «дублированные вершины на двух z», а как **constrained-рёбра с барьером смежности** +
честная односторонняя глубина узла (двусторонний z-скачок отложен на Стадию 4 — см. §8).

---

## 5. Стадия 3 — наивная интерполяция + контуринг (ЗАКРЫТА, гейт принят)

**Что делает.** Нарочно **наивная** база: P1-линейная поверхность на гранях + плотные изобаты;
угловатость/террасы намеренны (мотивация Стадии 4).

| Модуль | Что |
|---|---|
| `interpolate/sample.{h,cpp}` | `locateFace` (visibility-walk по orient2d, fallback на перебор); `baryDepth` (P1 барицентрика, точные площади `det2` в `__int128`, originals-exact); `sampleDepth` (nullopt вне оболочки) |
| `contour_tin.{h,cpp}` | `contourLevel` — face-marching: на грани уровень пересекает ровно 2 ребра → один `IsoSeg{double}`; tie-правило `z≥L="above"`; стены — барьеры |

**CLI.** `densify <chart> <out.iso> [interval]` — chart → CDT → резолв глубин → TinField → плотные
изобаты строго между source-уровнями (по умолч. 1 м).

**Гейт.** `gates/stage3_naive_isobaths.png` (до/после/правда + зум).

**Что проверяется.** `stage3_bracket_test`: **каждый** densified-сегмент уровня L лежит на грани,
чьи угловые глубины брекетят L (нарушений 0); originals точно; детерминизм. `sample_test`:
барицентрика по ручным значениям; locate внутри/вне; детерминизм. `contour_tin_test`: ручной
одно-треугольник (середины straddle-рёбер); уровень вне диапазона пуст; вершина ровно на уровне —
корректные/нулевые сегменты. `tin_field_test`: depth выровнен с вершинами, `faceDepths` в порядке a,b,c.
`wall_depth_test`: резолв убивает 0-шип у стены, non-wall узлы не тронуты, детерминизм.

**vs BRIEF.** §6 Стадия 3 — выполнено, с осознанными сужениями: только **P1** (Coons и вставка
refinement-вершин отложены — сглаживание спрятало бы террасы, которые гейт обязан показать; задача
040). Вырожденная wall-грань: контуринг уважает стену как барьер (отдельной «контур вдоль
break-line» ветки пока нет — см. §8).

---

## 6. Стадия 4 — advisory surface + morphology (В РАБОТЕ)

**Что построено и протестировано.**

| Модуль | Что |
|---|---|
| `geomorph/slope.{h,cpp}` | `faceSlope` — per-face градиент (dz/dx,dz/dy), наклон, экспозиция (aspect, −1 если плоско) |
| `geomorph/anisotropy.{h,cpp}` | per-vertex structure tensor S=Σ A·g·gᵀ по one-ring; `solve2x2` → `DirectionField{theta, coherence}` |
| `geomorph/confidence.{h,cpp}` | `confidenceAt` = exp(−(d/dRef)²), d = min расстояние до углов грани; C=1 у узла, →0 в зазорах |
| `interpolate/clough_tocher.{h,cpp}` | product/display C1 surface: vertex-gradient based Clough-Tocher с tension против звона; originals-pin через интерполяцию вершин |
| `interpolate/aniso_estimator.{h,cpp}` | общий фасад оценки `anisoEstimateAt`: MLS/TangentBlend/CloughTocher методы, k-ring wall barrier, hard-pin originals |
| `validate/error_metrics.{h,cpp}` | `regionReports` — сэмпл правды, P1 vs геоморф, RMSE/meanAbs/maxAbs по регионам (Channel/Bank/Slope/Wall) + reduction% |
| `debug/probe.*`, `export/probe_json.*`, `export/viewer_*` | визуальный gate/debug channel: слои, ориентиры, inserted points, viewer/probe export |

**CLI.** `stage4 <outdir>` — строит analytic Stage 4 mesh, сэмплит truth/naive/advisory/confidence
и пишет `metrics.txt`. `viewer-export`/`viewer-export-chart` — основной путь визуального гейта;
`vtk-export` — ParaView bundle.

**Гейты.** `gates/stage4_honest_geomorph_vs_naive.png` — честный негатив старого RMSE-headline.
Новые gate-кандидаты Stage 4 живут в viewer/probe и отдельных экспериментальных картинках
(`confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, wall/profile/headline gates).

**Главная находка (честно).** Геоморф-операторы НЕ получили стабильного RMSE-win над P1: MLS/
steered-mean/TangentBlend/часть C1-подходов часто ухудшали held-out error. Это меняет story:
значение product path — не «магически точнее P1», а **advisory chart-preserving reconstruction** с
видимой confidence, C1/display-гладкостью и морфологическими подсказками. Любой новый интерполянт
(Hormann, placement, DDT+thalweg) идёт как experiment с kill-criterion.

**Что проверяется.** `slope_test` (восток→aspect 90, север→0, плоско→−1, детерминизм);
`anisotropy_test` (solve2x2 на известных, линейное поле coherence=1, детерминизм);
`confidence_test` (=1 у узла, монотонно падает, ∈[0,1], детерминизм); `aniso_estimator_test`
(**originals-exact**, в диапазоне чарта и меняет поверхность, детерминизм); `error_metrics_test`
(конечные per-region статы, детерминизм; верная классификация регионов).

**vs BRIEF.** §6 Стадия 4 — **частично и с pivot.** Построено: slope/aspect, structure tensor,
confidence, C1/display surface, wall z-double, flow/curvature/bank/thalweg/carve/DDT/sliver/skeleton
эксперименты и probe/export infrastructure. Не закрыто как product: 094 wall-aware source contours,
085 visual probe gate, 083 skeleton+soundings thalweg, routing demo и финальная validation/story.
Главное расхождение: BRIEF §7 ждал positive naive-vs-geomorph delta; фактически delta не является
надёжным value proposition, поэтому продуктовая ценность переопределена как advisory morphology +
confidence + chart preservation.

---

## 7. Стадии 5–6 — НЕ начаты

- **Стадия 5 (routing-демо).** Product routing ещё не начат. План (бэклог 034–037): проходимость
  `synthetic_depth − draft − UKC` с переносом confidence; три режима (raw / naive /
  advisory/confidence) на одной области DEPARE 10–20, draft 12.5; опц. AIS-оверлей; гейт —
  три-режимная панель с видимой неопределённостью.
- **Стадия 6 (валидация + ассеты статьи).** Частично есть `validate/error_metrics` (RMSE по регионам).
  План (038–039): полная per-region таблица + headline error-reduction + экспорт гейтов/метрик/TIMELOG.

---

## 8. Что конкретно проверяется — по семьям инвариантов BRIEF §7

231 тест-кейс в прямом `leadline_tests` (свой харнес, `LL_TEST`), зелёные на снимке 2026-06-24.
Канонический тяжёлый прогон — `scripts/check.sh` (lint + pre-push build/ctest). Раскладка по §7:

| Инвариант (§7) | Что значит | Где проверяется |
|---|---|---|
| **Consistency** (hard) | каждый оригинальный соундинг/вершина контура воспроизведён точно (0 отклонения) | `chart_roundtrip…`, `stage2_enc_constraints…`, `stage3_originals_exact`, `aniso_originals_exact`, `real_ingest` (оба), `sample_barycentric` (в вершинах), `wall_depth` (non-wall), `cdt_input_carries_node_depth` |
| **Bracket** | синтетическая изобата между двумя source-контурами численно остаётся между ними (0 нарушений) | `stage3_bracket_no_violations`, `contour_tin_test` (single-triangle, vertex-on-level), `chart_test` (DEPARE-диапазон) |
| **Predicate exactness** | near-collinear / large-scale, где `double` врёт знаком, точный предикат даёт верный | `predicates_test` (orient2d/inCircle, масштаб 2^29), `cdt_test` (inCircle на со-окружностных), `anisotropy_solve2x2` |
| **Naive-vs-advisory delta** | честное сравнение с P1, но НЕ главный value proposition | `error_metrics_test`, `headline_*`, Stage 4 metrics. Негативные/смешанные результаты фиксируются как kill-criteria, не скрываются |
| **Wall-no-leak** | смежность/обход/контуринг не пересекают стену | `dcel_wall_blocks_adjacency`, `stage2_wall_no_leak…` |
| **Determinism** (цель проекта) | один вход → байт-идентичный выход | CDT, sample, slope, anisotropy, confidence, surface methods, DDT/sliver/skeleton/probe/viewer exports и др. |
| **Fidelity** (RMSE/mean-abs/max по регионам) | синтетика vs held-out правда | `validate/error_metrics` + `error_metrics_test` |
| **Visual gates** | сами картинки/viewer = критерий приёмки | `gates/` + probe/viewer (`085`); новые feature tasks должны показывать свой слой через probe |

---

## 9. Сводка «BRIEF §6 → факт»

| Стадия (BRIEF §6) | План | Факт | Дельта |
|---|---|---|---|
| 0 фундамент | exact predicates + grid | ✅ own `__int128`, kGridMax 2^29 | сверх: own вместо Shewchuk.c |
| 1 ingest | sparse-source, один чарт | ✅ M1 (аналитика) + M2 (EMODnet+ENC) | полностью |
| 2 CDT+стены+DCEL | CDT, break-edges, барьер | ✅ Anglada CDT, DCEL wall-барьер | own CDT; стена = constrained+барьер, не z-дубль |
| 3 интерполяция+контуринг | linear/Coons, плотные изобаты | ✅ P1 + face-marching | Coons/refinement отложены (040); wall-along-breakline ветки нет |
| 4 advisory surface + morphology | slope/flow/curv/thalweg/аниз/confidence/DEPARE-gap | ⚠ product path: C1/display+confidence+probe; experiments: flow/curv/thalweg/DDT/sliver/skeleton | pivot: value = advisory morphology/confidence, не guaranteed RMSE-win; 094/085/083 ещё product blockers |
| 5 routing-демо | три режима + confidence | ❌ не начато | бэклог 034–037 |
| 6 валидация+статья | RMSE + ассеты | ⚠ частично (`error_metrics`) | бэклог 038–039 |

---

## 10. Осознанные отклонения от BRIEF (зафиксированы в DECISIONS)

- **Own CDT (Bowyer–Watson + Anglada)** вместо Triangle — минимум зависимостей, DCEL и так свой.
- **Own тест-харнес** вместо Catch2 — офлайн, нулевая зависимость, тулчейн g++ 8.3.
- **`ingest` разбит на 5 файлов** (seabed/truth_field/contour_extract/sounding_sample/chart) и
  **нет отдельного `walls`** (wall-семантика в cdt_input+dcel) — иначе планировке BRIEF §5 следуем.
- **Стена = constrained-ребро + барьер смежности** (а не «дублированные вершины на двух z»);
  двусторонний z-скачок отложен.
- **Стадия 4: pivot product story** — geomorph не обязан бить P1 по RMSE; ценность v1 =
  chart-preserving advisory surface + confidence + morphology/probe. Отрицательные RMSE-результаты
  остаются частью validation, но не headline.
- **Product/experiment split:** Clough-Tocher display/confidence/viewer — product path v1; MLS/DDT/
  sliver/skeleton/Hormann/placement — experiment path до отдельного решения.

---

## 11. Как прогнать

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
( cd build/debug && ctest --output-on-failure )     # инварианты
./build/debug/leadline stage1 out/                  # аналитика: truth.grid + sparse.chart
./build/debug/leadline cdt out/sparse.chart out/a.tin
./build/debug/leadline densify out/sparse.chart out/a.iso 1.0
./build/debug/leadline stage4 out/                  # advisory fields + metrics.txt
./build/debug/leadline viewer-export out/           # probe/viewer gate bundle
```
Рендер гейтов — Python/C++ tools в `tools/` (только графика/диагностика); интерактивный gate —
viewer/probe из 085.
