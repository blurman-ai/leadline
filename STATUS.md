# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-19._

## Фаза

**M1 ДОСТИГНУТ (гейт Стадии 1 на аналитике) → M2 (реальные данные).** Фундамент + весь
аналитический путь Стадии 1 собраны и зелёные; первая видимая цель есть.

## Текущие цели

**M1 — гейт Стадии 1 на аналитике** (первая видимая цель): разреженный чарт поверх
хиллшейда скрытой правды → `gates/stage1_sparse_over_truth.png`.
**M2 — тот же гейт на реальных публичных данных** (EMODnet DTM + NOAA ENC S-57) →
`gates/stage1_real_sparse_over_truth.png`.

Реальные данные — это вход + held-out truth для валидации, **не обучение** (leadline
детерминирован, ML тут нет). Аналитика идёт первой как офлайн-детерминированный CI-фикстур;
модули 006–009 source-agnostic, реальные данные проходят через те же модули.

Прогресс: **11 / 14** (фундамент + M1 готовы; 014 линтеры/CI — вне исходной нумерации).

```
Фундамент (стадия 0) — ГОТОВ:
[x] 001 doc skeletons          [x] 004 exact predicates (+exactness tests)
[x] 002 cmake + test harness   [x] 014 linters + checkers + CI
[x] 003 integer grid + geom

M1 (аналитика, офлайн) — ДОСТИГНУТ ✓:
[x] 005 analytic seabed        [x] 008 DEPARE 10–20 + wall
[x] 006 coarse contours        [x] 009 render hillshade+overlay
[x] 007 sparse soundings       [x] 010 stage-1 gate + invariant  ← M1 ✓

M2 (реальные публичные данные) — следующее:
[x] 011 EMODnet/GEBCO DTM ingest
[x] 012 NOAA ENC (S-57) real chart features
[ ] 013 stage-1 gate on real data + invariant     ← M2
```

## Что уже есть

- **Гейт M1:** `gates/stage1_sparse_over_truth.png` — разреженный чарт над хиллшейдом правды.
- **Код пайплайна:** `predicates`/`quantizer`/`grid` (фундамент) + `seabed`, `truth_field`,
  `contour_extract`, `sounding_sample`, `chart` (Стадия 1). Бинарь: `gen-seabed`, `stage1`.
- **Рендер:** `tools/render_stage1.py` (Python, только графика).
- **Реальные данные (M2):** `tools/ingest_dtm.py` (rasterio) → реальный EMODnet-тайл проходит
  тот же пайплайн; фикстура `tests/fixtures/real/trench_80.grid` + `SOURCE.md`.
- **Тесты:** свой харнес + **24 теста** (incl. real EMODnet ingest round-trip) — зелёные.
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- Бэклог: 12 done в `completed/`, 2 в `new/` (012–013) + `backlog/README.md`.
- GitHub: `blurman-ai/leadline` (private); CI зелёный.

## Блокеры / ожидания

- Нет технических блокеров. Фундамент + M1 закрыты, все гейты зелёные.
- Открытый вопрос: лицензия (`LICENSE` ещё нет; BRIEF §5 хочет пермиссивную MIT/BSD).
- Реальные данные (M2) тянутся в `data/` (gitignored) скриптами; крошечные фикстуры — в `tests/fixtures/`.
- GDAL-предусловие M2 **решено**: `rasterio`/`pyogrio` (GDAL в wheel) поставлены через pip без
  системной установки; ingest-граница — Python (DECISIONS/THIRD_PARTY).

## Следующий шаг

**M2 продолжение:** `012` (NOAA ENC S-57 → реальные DEPARE/контуры/соундинги через `pyogrio`),
затем `013` (гейт Стадии 1 на реальных данных + инвариант). EMODnet ingest (011) готов.
