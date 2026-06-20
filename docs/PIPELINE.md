# PIPELINE.md — как устроен leadline и что конкретно проверяется (as-built vs BRIEF)

_Снимок «как оно сейчас на самом деле», 2026-06-20._ Источник истины по сделанному — `git` +
[TIMELOG.md](../TIMELOG.md); по scope — [BRIEF.md](../BRIEF.md) §6 и [ROADMAP.md](ROADMAP.md);
методы Стадии 4 — [GEOMORPHOLOGY_METHODS.md](GEOMORPHOLOGY_METHODS.md). Эта дока описывает **что
происходит в коде** и **чем это отличается от BRIEF**. Где дока и BRIEF расходятся — BRIEF
авторитетнее по замыслу, эта дока честнее по факту.

---

## 0. Идея и инвариантная философия

leadline берёт **разреженный векторный чарт** (контуры + соундинги + DEPARE + стены) и сгущает
изобаты *между* charted-контурами так, чтобы поверхность читалась как реальная геоморфология,
**никогда не противореча источнику**. Поверхность — **только TIN** (нерегулярная триангуляция
Делоне с ограничениями); растровой сетки в пайплайне нет (плотный DTM — только held-out правда
для валидации).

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
                          geomorph/{slope,anisotropy,confidence} + interpolate/aniso_estimator
                                              (Стадия 4 — построено, см. §4)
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

**CLI.** `cdt <chart> <out.tin>` (CDT + резолв глубин стен + `.tin` v2); `triangulate <chart> <out.tin>`
(неограниченная Делоне).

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

## 6. Стадия 4 — геоморфология (В РАБОТЕ; заглавное число — честный ОТРИЦАТЕЛЬНЫЙ результат)

**Что построено и протестировано.**

| Модуль | Что |
|---|---|
| `geomorph/slope.{h,cpp}` | `faceSlope` — per-face градиент (dz/dx,dz/dy), наклон, экспозиция (aspect, −1 если плоско) |
| `geomorph/anisotropy.{h,cpp}` | per-vertex structure tensor S=Σ A·g·gᵀ по one-ring; `solve2x2` → `DirectionField{theta, coherence}` |
| `geomorph/confidence.{h,cpp}` | `confidenceAt` = exp(−(d/dRef)²), d = min расстояние до углов грани; C=1 у узла, →0 в зазорах |
| `interpolate/aniso_estimator.{h,cpp}` | `AnisoField` + `anisoEstimateAt` — steered квадратичный MLS по k-ring со steered-гауссовыми весами; originals-pin; clamp в bracket; fallback на P1 |
| `validate/error_metrics.{h,cpp}` | `regionReports` — сэмпл правды, P1 vs геоморф, RMSE/meanAbs/maxAbs по регионам (Channel/Bank/Slope/Wall) + reduction% |

**CLI.** `stage4 <outdir>` — строит mesh, сэмплит правду naive-P1 и геоморфом, пишет 4 сетки
(truth/naive/geomorph/confidence) + metrics.txt.

**Гейт.** `gates/stage4_honest_geomorph_vs_naive.png` — честный: геоморф **хуже**.

**⚠ Заглавная находка (честно, §7).** Геоморф НЕ бьёт наив — ни steered-mean, ни квадратичный MLS,
ни изо-, ни анизо. На аналитике (канал) **−38…−47%**, на реальном EMODnet-троге (overall)
**−23…−32%** (везде хуже). Причина: **P1 на Делоне-TIN уже почти оптимален** — интерполирует точно
через все узлы, точен на линейном; аппроксимирующие методы (kernel-mean, MLS) переоценивают кривизну
из разреженных данных и размывают. Это и есть «human-years frontier» (BRIEF §6/§8). Параметры под
ложный выигрыш **не подгонялись**, ложный гейт **не отгружен** (стоп-флаг 030 соблюдён).

**Что проверяется.** `slope_test` (восток→aspect 90, север→0, плоско→−1, детерминизм);
`anisotropy_test` (solve2x2 на известных, линейное поле coherence=1, детерминизм);
`confidence_test` (=1 у узла, монотонно падает, ∈[0,1], детерминизм); `aniso_estimator_test`
(**originals-exact**, в диапазоне чарта и меняет поверхность, детерминизм); `error_metrics_test`
(конечные per-region статы, детерминизм; верная классификация регионов).

**vs BRIEF.** §6 Стадия 4 — **частично**. Построено: per-face slope/aspect, structure tensor
(направление+coherence), анизотропная интерполяция (попытка), **поле confidence** (§0.5).
**Не построено** (бэклог `new/`): кривизна → гребни/банки (025), направление стока (026),
накопление (027), **тальвеги** (028), drainage enforcement / ANUDEM (029), **DEPARE-gap
discriminator** (032). Главное расхождение: BRIEF §7 ждёт «naive-vs-geomorph delta», доказывающую
ценность слоя — **по факту delta отрицательная**; ценность переопределена как *описание* морфологии
+ confidence, а не выигрыш точности (попытка лучшего интерполянта Clough-Tocher/natural-neighbour —
отложена). Источники под всё это — в `docs/GEOMORPHOLOGY_METHODS.md`.

---

## 7. Стадии 5–6 — НЕ начаты

- **Стадия 5 (routing-демо).** Модуля `routing` нет. План (бэклог 034–037): проходимость
  `synthetic_depth − draft − UKC` с переносом confidence; три режима (raw / naive /
  geomorphology-advisory) на одной области DEPARE 10–20, draft 12.5; опц. AIS-оверлей; гейт —
  три-режимная панель с видимой неопределённостью.
- **Стадия 6 (валидация + ассеты статьи).** Частично есть `validate/error_metrics` (RMSE по регионам).
  План (038–039): полная per-region таблица + headline error-reduction + экспорт гейтов/метрик/TIMELOG.

---

## 8. Что конкретно проверяется — по семьям инвариантов BRIEF §7

~56 тест-кейсов (свой харнес, `LL_TEST`), зелёные, `scripts/check.sh` чист. Раскладка по §7:

| Инвариант (§7) | Что значит | Где проверяется |
|---|---|---|
| **Consistency** (hard) | каждый оригинальный соундинг/вершина контура воспроизведён точно (0 отклонения) | `chart_roundtrip…`, `stage2_enc_constraints…`, `stage3_originals_exact`, `aniso_originals_exact`, `real_ingest` (оба), `sample_barycentric` (в вершинах), `wall_depth` (non-wall), `cdt_input_carries_node_depth` |
| **Bracket** | синтетическая изобата между двумя source-контурами численно остаётся между ними (0 нарушений) | `stage3_bracket_no_violations`, `contour_tin_test` (single-triangle, vertex-on-level), `chart_test` (DEPARE-диапазон) |
| **Predicate exactness** | near-collinear / large-scale, где `double` врёт знаком, точный предикат даёт верный | `predicates_test` (orient2d/inCircle, масштаб 2^29), `cdt_test` (inCircle на со-окружностных), `anisotropy_solve2x2` |
| **Naive-vs-geomorph delta** | error-reduction Стадии 4 над Стадией 3 (число «слой оправдан») | `error_metrics_test` (+ `stage4` metrics). **Сейчас отрицательная** — честно показано |
| **Wall-no-leak** | смежность/обход/контуринг не пересекают стену | `dcel_wall_blocks_adjacency`, `stage2_wall_no_leak…` |
| **Determinism** (цель проекта) | один вход → байт-идентичный выход | ~13 кейсов: cdt, sample, slope, anisotropy, confidence, aniso, error_metrics, stage3_densify, wall_depth, seabed, sounding… |
| **Fidelity** (RMSE/mean-abs/max по регионам) | синтетика vs held-out правда | `validate/error_metrics` + `error_metrics_test` |
| **Visual gates** | сами картинки = критерий приёмки | `gates/` (Стадии 1–4) |

---

## 9. Сводка «BRIEF §6 → факт»

| Стадия (BRIEF §6) | План | Факт | Дельта |
|---|---|---|---|
| 0 фундамент | exact predicates + grid | ✅ own `__int128`, kGridMax 2^29 | сверх: own вместо Shewchuk.c |
| 1 ingest | sparse-source, один чарт | ✅ M1 (аналитика) + M2 (EMODnet+ENC) | полностью |
| 2 CDT+стены+DCEL | CDT, break-edges, барьер | ✅ Anglada CDT, DCEL wall-барьер | own CDT; стена = constrained+барьер, не z-дубль |
| 3 интерполяция+контуринг | linear/Coons, плотные изобаты | ✅ P1 + face-marching | Coons/refinement отложены (040); wall-along-breakline ветки нет |
| 4 геоморфология | slope/flow/curv/thalweg/аниз/confidence/DEPARE-gap | ⚠ slope+structure-tensor+аниз+confidence; **delta отрицательная** | flow/curvature/thalweg/drainage/DEPARE-gap НЕ сделаны (025–029, 032) |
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
- **Стадия 4: честный отрицательный результат** — geomorph не бьёт P1; ценность переопределена
  (описание морфологии + confidence). Это соответствует духу BRIEF §0 («честный разрыв — это и есть
  суть, а не дефект») и §8 («human-years frontier»).

---

## 11. Как прогнать

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
( cd build/debug && ctest --output-on-failure )     # инварианты
./build/debug/leadline stage1 out/                  # аналитика: truth.grid + sparse.chart
./build/debug/leadline cdt out/sparse.chart out/a.tin
./build/debug/leadline densify out/sparse.chart out/a.iso 1.0
./build/debug/leadline stage4 out/                  # геоморф + metrics.txt (отрицательная delta)
```
Рендер гейтов — Python в `tools/` (только графика): `render_stage1.py`, `render_stage3.py`,
`render_tin.py`, `view_triangulation.py`.
