# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-20._

## Фаза

**Стадия 2 (CDT) — в работе.** Стадия 1 полностью закрыта: на синтетике (M1) и на реальных
публичных данных (M2 — EMODnet DTM + NOAA ENC S-57), оба гейта зелёные. Начата Стадия 2:
базовая Делоне-триангуляция на точных предикатах.

## Текущая цель (Стадия 2)

Constrained Delaunay над соундингами + вершинами контуров, break-edges/стены, DCEL.
**Гейт Стадии 2:** сырой TIN (wireframe + flat-shade), стены подсвечены, «ничего не течёт
через стену». Сейчас сделана только база (Делоне без ограничений) — гейт ещё не собран.

```
Фундамент (стадия 0) — ГОТОВ:
[x] 001 doc skeletons   [x] 002 cmake+harness   [x] 003 integer grid+geom
[x] 004 exact predicates (+exactness tests)     [x] 014 linters + checkers + CI

Стадия 1 — ЗАКРЫТА (M1 аналитика ✓ + M2 реальные данные ✓):
[x] 005 analytic seabed   [x] 006 coarse contours   [x] 007 sparse soundings
[x] 008 DEPARE 10–20 + wall   [x] 009 render hillshade+overlay
[x] 010 stage-1 gate + invariant  ← M1 ✓
[x] 011 EMODnet DTM ingest   [x] 012 NOAA ENC (S-57)   [x] 013 stage-1 gate real ← M2 ✓

Стадия 2 — В РАБОТЕ:
[x] Делоне-триангуляция (Bowyer–Watson) на exact-предикатах (cdt::delaunay)
[x] TIN-вьюер (zoom/pan) + статический рендер TIN  → gates/tin_real_emodnet.png (прогресс)
[ ] ограниченные рёбра (контуры/коастлайны как immutable-constraints)
[ ] break-edges + стены (дубль-вершины на двух z, флаг wall) + DCEL с разрывом смежности
[ ] ГЕЙТ Стадии 2 (TIN со стенами, «ничего не течёт») + инвариант-тест
```

## Что уже есть

- **Гейты Стадии 1:** `gates/stage1_sparse_over_truth.png` (M1, синтетика),
  `stage1_real_sparse_over_truth.png` (M2, реальный EMODnet), `real_enc_chart_us5ny1cm.png`
  (реальные ENC-объекты). **Прогресс-рендер Стадии 2:** `tin_real_emodnet.png` (ещё не гейт).
- **Код пайплайна:** `predicates`/`quantizer`/`grid` + `seabed`, `truth_field`, `contour_extract`,
  `sounding_sample`, `chart`; **новое: `cdt`** (Делоне, Bowyer–Watson). Бинарь: `gen-seabed`,
  `stage1`, `stage1-grid` + команда триангуляции.
- **Ingest реальных данных:** `tools/ingest_dtm.py` (EMODnet GeoTIFF, rasterio), `tools/ingest_s57.py`
  (NOAA ENC S-57, pyogrio+shapely); `tools/chartio.py` + `render_stage1.py`/`render_chart.py`;
  **новое: `tools/render_tin.py`, `tools/view_triangulation.py`** (plotly, интерактивный TIN).
- **Тесты:** свой харнес; добавлен `cdt_test` (Делоне). Зелёные на последнем CI
  (точный счёт — `ctest`).
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **Лицензия:** `LICENSE` — MIT (закрыт прежний открытый вопрос).
- Фикстуры реальных данных: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Бэклог: 14 done в `completed/`, `new/` **пуст** (задачи Стадии 2 ещё не заведены).
  GitHub: `blurman-ai/leadline` (private).

## Блокеры / ожидания

- Технических блокеров нет; Стадия 1 закрыта, гейты зелёные, лицензия проставлена.
- **Процесс:** Стадия 2 пошла кодом до заведения задач в `backlog/new/` — очередь стоит наполнить
  (CDT-ядро → стены-как-break-edges → гейт), вести по одной задаче за раз с гейтом.
- Bulk-данные тянутся в `data/` (gitignored); фикстуры (КБ) — в `tests/fixtures/`
  (EMODnet attribution / NOAA public domain).

## Следующий шаг

**Достроить Стадию 2 до гейта:** ограниченные рёбра (immutable-constraints из контуров/
коастлайнов) → break-edges со стенами + DCEL (разрыв смежности через стену) → гейт «сырой TIN
со стенами, ничего не течёт» + инвариант-тест.
