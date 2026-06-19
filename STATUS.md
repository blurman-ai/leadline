# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-19._

## Фаза

**M1 и M2 ДОСТИГНУТЫ → Стадия 2 (CDT).** Весь путь Стадии 1 закрыт на синтетике (M1) и на
реальных публичных данных (M2 — EMODnet DTM + NOAA ENC S-57). Дальше — триангуляция (CDT).

## Текущие цели

**M1 — гейт Стадии 1 на аналитике** (первая видимая цель): разреженный чарт поверх
хиллшейда скрытой правды → `gates/stage1_sparse_over_truth.png`.
**M2 — тот же гейт на реальных публичных данных** (EMODnet DTM + NOAA ENC S-57) →
`gates/stage1_real_sparse_over_truth.png`.

Реальные данные — это вход + held-out truth для валидации, **не обучение** (leadline
детерминирован, ML тут нет). Аналитика идёт первой как офлайн-детерминированный CI-фикстур;
модули 006–009 source-agnostic, реальные данные проходят через те же модули.

Прогресс: **14 / 14** (всё Стадии 1 готово; 014 линтеры/CI — вне исходной нумерации).

```
Фундамент (стадия 0) — ГОТОВ:
[x] 001 doc skeletons          [x] 004 exact predicates (+exactness tests)
[x] 002 cmake + test harness   [x] 014 linters + checkers + CI
[x] 003 integer grid + geom

M1 (аналитика, офлайн) — ДОСТИГНУТ ✓:
[x] 005 analytic seabed        [x] 008 DEPARE 10–20 + wall
[x] 006 coarse contours        [x] 009 render hillshade+overlay
[x] 007 sparse soundings       [x] 010 stage-1 gate + invariant  ← M1 ✓

M2 (реальные публичные данные) — ДОСТИГНУТ ✓:
[x] 011 EMODnet/GEBCO DTM ingest
[x] 012 NOAA ENC (S-57) real chart features
[x] 013 stage-1 gate on real data + invariant     ← M2 ✓
```

## Что уже есть

- **Гейты:** `gates/stage1_sparse_over_truth.png` (M1, синтетика), `stage1_real_sparse_over_truth.png`
  (M2, реальный EMODnet), `real_enc_chart_us5ny1cm.png` (реальные ENC-объекты).
- **Код пайплайна:** `predicates`/`quantizer`/`grid` + `seabed`, `truth_field`, `contour_extract`,
  `sounding_sample`, `chart`. Бинарь: `gen-seabed`, `stage1`, `stage1-grid`.
- **Ingest реальных данных:** `tools/ingest_dtm.py` (EMODnet GeoTIFF, rasterio), `tools/ingest_s57.py`
  (NOAA ENC S-57, pyogrio+shapely); `tools/chartio.py` + `render_stage1.py`/`render_chart.py`.
- **Тесты:** свой харнес + **25 тестов** (predicates exactness, geometry, pipeline, real EMODnet
  и real ENC round-trip) — зелёные.
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- Фикстуры реальных данных: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Бэклог: 14 done в `completed/`, `new/` пуст. GitHub: `blurman-ai/leadline` (private).

## Блокеры / ожидания

- Нет технических блокеров. Стадия 1 закрыта на синтетике и на реальных данных; все гейты зелёные.
- Открытый вопрос: лицензия (`LICENSE` ещё нет; BRIEF §5 хочет пермиссивную MIT/BSD).
- Bulk-данные тянутся в `data/` (gitignored); фикстуры (КБ) — в `tests/fixtures/` (EMODnet attribution / NOAA public domain).

## Следующий шаг

**Стадия 2 — CDT** (BRIEF §6): exact-предикаты (готовы) → constrained Delaunay над
соундингами+вершинами контуров, break-edges/стены, DCEL; гейт — сырой TIN со стенами.
