# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-24._

## Фаза

**Стадия 4 (геоморфология/advisory surface) — В РАБОТЕ; headline переформулирован.**
Стадии 1–3 закрыты (гейты приняты). Старый headline «геоморф должен побить P1 по RMSE» признан
неверным для текущих данных: P1 на Делоне-TIN оказался сильной базой, а MLS/steered-mean/часть C1
операторов часто размывали поверхность. Это не провал, а граница продукта: leadline строит
**chart-preserving advisory-реконструкцию** с явной confidence/морфологией, а не обещает
authoritative-depth или гарантированное RMSE-улучшение.

**Product path (канон v1):** constrained TIN → P1 baseline → C1/display surface (сейчас
Clough-Tocher с натяжением градиентов) → confidence → probe/viewer gate → честная per-region
валидация. Ценность: исходные chart constraints сохранены, поверхность пригодна для симуляции/
appraisal и показывает, где ей нельзя доверять.

**Experiment path:** MLS/TangentBlend/DDT/sliver-refine/skeleton/Hormann/placement operators — это
лабораторные гипотезы со своими kill-criteria и gate-картинками. Они могут стать product path только
после отдельного теста, визуального гейта и записи решения.

## База (Стадия 3) — закрыта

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

Стадия 4 — В РАБОТЕ (advisory surface + morphology; методы в docs/GEOMORPHOLOGY_METHODS.md):
[x] slope/aspect · confidence · C1 display surface · wall z-double · probe/export infrastructure
[~] curvature/flow/thalweg/carve/DDT/sliver/skeleton — реализованы частично как эксперименты/гейты
[ ] product closure: 094 wall-aware source contours · 085 visual probe gate · 083 skeleton+anchor thalweg
[ ] validation/story: честная per-region RMSE + confidence/advisory framing, без ложного «geomorph beats P1»
```

## Что уже есть

- **Гейты:** Stage 1–3 закрыты; Stage 4 имеет честный негативный гейт
  `gates/stage4_honest_geomorph_vs_naive.png` и набор экспериментальных гейтов
  (`headline_*`, `confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, wall/profile и др.).
- **Product-пайплайн:** `predicates`/`quantizer`/`grid` + sparse chart ingest → CDT/DCEL/wall barrier →
  `tin_field` P1 baseline → `CloughTocher` display/advisory surface → confidence → VTK/viewer/probe export.
- **Experiment-пайплайн:** `MLS/TangentBlend`, DDT, sliver/off-center refinement, thalweg/skeleton/carve,
  local feature detectors, Hormann/placement backlog. Эти модули не являются product default без отдельного
  решения и gate.
- **Тесты:** прямой `leadline_tests` сейчас даёт 231/0; `scripts/check.sh` остаётся каноническим тяжёлым
  гейтом (lint + pre-push build/ctest).
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **Лицензия:** `LICENSE` — MIT.
- Фикстуры реальных данных: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Бэклог: Stage 4 сейчас ведётся через WIP 083/085/094 и новый блок 087–091. GitHub:
  `blurman-ai/leadline` (private).

## Блокеры / ожидания

- **094 wall-aware contour extraction**: изобаты у стенки сейчас отстоят наружу из-за marching-squares
  по дискретному truth без знания break-line. Это product-блокер для корректной стены.
- **085 probe viewer gate**: кодовая инфраструктура есть, но интерактивный визуальный гейт должен быть
  принят глазами автора.
- **083 skeleton+soundings thalweg**: текущий первичный путь для канала; блокирует честное закрытие
  асимметричных русел/плоских карманов.
- `scripts/check.sh` считается каноном проверки; ручной `ctest --test-dir build` на CMake 3.18 может
  показывать 0 тестов, запускать надо из каталога сборки или через hook.

## Следующий шаг

1. Закрыть 094: wall-aware контуры у break-line, чтобы source geometry не порождала shelf/sliver у стены.
2. Довести 085 до визуального `/view`-гейта и сделать probe обязательным каналом для новых feature tasks.
3. Продолжить 083 как первичный channel/thalweg path. 087 можно брать независимо; 088 требует сначала
   визуального аудита per-face vs vertex-gradient; 089–091 зависят от этого блока.
