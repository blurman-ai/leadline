# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-20._

## Фаза

**Стадия 4 (геоморфология) — В РАБОТЕ; заглавное число — честный ОТРИЦАТЕЛЬНЫЙ результат.**
Стадии 1–3 закрыты (гейты приняты). Построена и протестирована инфраструктура Стадии 4: сэмплер
поверхности (барицентрика, точные предикаты), per-face slope/aspect, structure tensor +
direction/coherence, анизотропный эстиматор (квадратичный MLS), валидатор per-region RMSE.
**Главная находка (честно, §7):** геоморф НЕ бьёт наив — ни MLS, ни steered-mean, ни изо-/анизо —
на аналитике (канал −38…−47%) и на реальном EMODnet-троге (overall −23…−32%). Причина: P1 на
Делоне-TIN уже почти оптимален; аппроксимирующие методы его размывают. Это «human-years frontier»
(BRIEF §6/§8). НЕ подгонял ради фальшивого выигрыша, НЕ отгрузил ложный гейт (см. TIMELOG).
**План (реframe):** не выдавать ложный headline; ценность слоя — описание морфологии + confidence.
Достроить confidence (§0.5) + честный гейт (геоморфометрия + confidence + честная RMSE-таблица).
Лучший интерполянт (Clough-Tocher/natural-neighbour) — отдельная попытка побить P1, отложена.

## Текущая цель (Стадия 3) — сделано

Densify изобат между source-контурами наивной (P1-линейной) интерполяцией; нарочно видны
террасы/изломы (мотивация Стадии 4). **Гейт Стадии 3:** до/после/правда + зум, наив угловат
против гладкой правды, у стены нет «бычьего глаза».

```
Фундамент (стадия 0) — ГОТОВ:
[x] 001 doc skeletons   [x] 002 cmake+harness   [x] 003 integer grid+geom
[x] 004 exact predicates (+exactness tests)     [x] 014 linters + checkers + CI

Стадия 1 — ЗАКРЫТА (M1 аналитика ✓ + M2 реальные данные ✓):
[x] 005 analytic seabed   [x] 006 coarse contours   [x] 007 sparse soundings
[x] 008 DEPARE 10–20 + wall   [x] 009 render hillshade+overlay
[x] 010 stage-1 gate + invariant  ← M1 ✓
[x] 011 EMODnet DTM ingest   [x] 012 NOAA ENC (S-57)   [x] 013 stage-1 gate real ← M2 ✓

Стадия 2 — ЗАКРЫТА (гейт отсмотрен автором ✓):
[x] 015 constrained-рёбра (Anglada)  [x] 016 адаптер чарт→вход CDT  [x] 017 DCEL + wall-барьер
[x] 018 команда `cdt` + .tin v2 + гейт  [x] 019 инварианты в CI  → gates/stage2_cdt_analytic.png ✓

Стадия 3 — ЗАКРЫТА (гейт отсмотрен автором ✓):
[x] 020 P1-поверхность над CDT (`tin_field`) + честная глубина узлов стены (убит 0-шип)
[x] 021 face-marching изобаты (`contour_tin`): tie-правило, детерминизм, bracket-консистентность
[x] 022 команда `densify` + .iso + гейт-триптих  → gates/stage3_naive_isobaths.png ✓

Стадия 4 — В РАБОТЕ (геоморфология; задачи 024–040 в new/, методы в docs/GEOMORPHOLOGY_METHODS.md):
[ ] 024 slope/aspect → 025 кривизна → 026 сток → 027 накопление → 028 тальвеги → 029 drainage
[ ] 030 анизотропия · 031 confidence · 032 DEPARE-gap · 033 гейт (заглавная фигура наив/геоморф/правда)
```

## Что уже есть

- **Гейт Стадии 3:** `gates/stage3_naive_isobaths.png` (до/после/правда + зум: наив угловат
  террасами против гладкой правды, у стены нет «бычьего глаза»). Гейты Стадии 2:
  `gates/stage2_cdt_analytic.png`, `_enc_us5ny1cm.png`.
- **Код пайплайна:** `predicates`/`quantizer`/`grid` + `seabed`, `truth_field`, `contour_extract`,
  `sounding_sample`, `chart`, `cdt` (Делоне + constrained), `cdt_input` (адаптер + честная глубина
  стен), `dcel` (half-edge + wall-барьер), **`tin_field`** (P1-поверхность), **`contour_tin`**
  (face-marching). Бинарь: `gen-seabed`, `stage1`, `stage1-grid`, `triangulate`, `cdt`, **`densify`**.
- **Рендер:** `tools/render_stage3.py` (триптих-гейт), `render_tin.py`, `view_triangulation.py`
  (plotly .tin v2) + Stage-1 рендеры/ingest.
- **Тесты (51):** + `cdt_input` (dedup/wall), `dcel`, `stage2_invariants`, `wall_depth` (зубы),
  `tin_field`, `contour_tin` (ручные кейсы), `stage3_bracket`. Зелёные, `scripts/check.sh` чист.
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **Лицензия:** `LICENSE` — MIT.
- Фикстуры реальных данных: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Бэклог: задачи 015–022 в `completed/`. GitHub: `blurman-ai/leadline` (private).

## Блокеры / ожидания

- **Гейт Стадии 3 ждёт автора** — единственное, что отделяет от Стадии 4 (правило гейтов).
- Технических блокеров нет; `scripts/check.sh` зелёный.
- Честные ограничения (не блокеры, отложены): стена с одним z НЕ передаёт двусторонний скачок
  (z-дубль → Стадия 4); полный географический bracket требует полигонизации (отложен); CDT
  перестраивает смежность за O(C·T) (хватает для гейта).

## Следующий шаг

**Автор отсматривает `gates/stage3_naive_isobaths.png`** (наив угловат против гладкой правды —
нарочно). После «ок» — Стадия 4: геоморфология над TIN (slope/flow/curvature, thalwegs,
анизотропная интерполяция, поле confidence) — там наив должен быть побит.
