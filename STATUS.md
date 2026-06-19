# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-20._

## Фаза

**Стадия 2 (CDT + стены + DCEL) — РЕАЛИЗОВАНА; гейт ждёт отсмотра автором.** Весь объём
Стадии 2 построен и самопроверен: constrained Delaunay, стены как break-edges, своя DCEL,
гейт-картинки и инвариант-тесты в CI. По правилу гейтов Стадия 3 **не стартует**, пока автор
не отсмотрит `gates/stage2_cdt_analytic.png`.

## Текущая цель (Стадия 2) — сделано

Constrained Delaunay над соундингами + вершинами контуров, break-edges/стены, DCEL.
**Гейт Стадии 2:** сырой TIN, контуры — рёбра сетки, стены подсвечены, «ничего не течёт
через стену». Собран на аналитике и на реальном ENC.

```
Фундамент (стадия 0) — ГОТОВ:
[x] 001 doc skeletons   [x] 002 cmake+harness   [x] 003 integer grid+geom
[x] 004 exact predicates (+exactness tests)     [x] 014 linters + checkers + CI

Стадия 1 — ЗАКРЫТА (M1 аналитика ✓ + M2 реальные данные ✓):
[x] 005 analytic seabed   [x] 006 coarse contours   [x] 007 sparse soundings
[x] 008 DEPARE 10–20 + wall   [x] 009 render hillshade+overlay
[x] 010 stage-1 gate + invariant  ← M1 ✓
[x] 011 EMODnet DTM ingest   [x] 012 NOAA ENC (S-57)   [x] 013 stage-1 gate real ← M2 ✓

Стадия 2 — РЕАЛИЗОВАНА (гейт ждёт автора):
[x] Делоне (Bowyer–Watson) на exact-предикатах (cdt::delaunay)
[x] 015 constrained-рёбра (Anglada): вставка + дробление + отказ на пересечениях
[x] 016 адаптер чарт→вход CDT (дедуп вершин, флаг wall)
[x] 017 своя DCEL (half-edge) с разрывом смежности на стенах (neighborFace через стену = −1)
[x] 018 команда `cdt` + .tin v2 + рендер гейта  → gates/stage2_cdt_analytic.png, _enc_us5ny1cm.png
[x] 019 инварианты в CI: constraint-preservation + originals-exact + wall-no-leak + детерминизм
[ ] ← ГЕЙТ: автор отсматривает картинку (после этого — Стадия 3)
```

## Что уже есть

- **Гейты Стадии 2:** `gates/stage2_cdt_analytic.png` (контуры-рёбра + стена + глубины),
  `gates/stage2_cdt_enc_us5ny1cm.png` (реальный NOAA ENC). Интерактив (zoom/pan):
  `data/stage2/view_analytic_cdt.html`, `view_enc_cdt.html`.
- **Код пайплайна:** `predicates`/`quantizer`/`grid` + `seabed`, `truth_field`, `contour_extract`,
  `sounding_sample`, `chart`, `cdt` (Делоне + **constrained Delaunay**), **`cdt_input`** (адаптер
  чарта), **`dcel`** (half-edge + wall-барьер). Бинарь: `gen-seabed`, `stage1`, `stage1-grid`,
  `triangulate`, **`cdt`**.
- **Рендер:** `tools/render_tin.py` (PNG-гейт), `tools/view_triangulation.py` (plotly, .tin v2:
  контуры синие, стены чёрные, узлы по глубине) + Stage-1 рендеры/ingest.
- **Тесты (41):** добавлены `cdt_test` (constrained + split + crossing-guard + детерминизм),
  `cdt_input_test`, `dcel_test`, `stage2_invariants_test`. Все зелёные, `scripts/check.sh` чист.
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **Лицензия:** `LICENSE` — MIT.
- Фикстуры реальных данных: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Бэклог: задачи 015–019 в `completed/`. GitHub: `blurman-ai/leadline` (private).

## Блокеры / ожидания

- **Гейт Стадии 2 ждёт автора** — это единственное, что отделяет от Стадии 3 (правило гейтов).
- Технических блокеров нет; `scripts/check.sh` зелёный, CI зелёный.
- Известное ограничение (не блокер): вставка ограничений перестраивает смежность за O(C·T) —
  достаточно для размеров гейта; оптимизация — future work, если профиль покажет.
- Пересекающиеся ограничения (стена×контур) пока **отвергаются** (v1: один чарт без
  edge–edge, BRIEF §8) — в текущих чартах их нет.

## Следующий шаг

**Автор отсматривает `gates/stage2_cdt_analytic.png`** (контуры стали рёбрами сетки, стена —
break-edge, через неё ничего не сшито). После «ок» — Стадия 3: линейная/Coons интерполяция на
гранях + контуринг по TIN (densify изобат между контурами).
