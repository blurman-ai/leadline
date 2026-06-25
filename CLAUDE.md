# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Отвечай по-русски. Тепло и по-человечески, эмоциональная поддержка приветствуется.
Пиши коротко, предметно, без лишней болтовни.

## What this is

Leadline densifies isobaths *between* charted depth contours so a seabed TIN reads
with real geomorphology (channels, banks, slopes, walls) while never contradicting
the source chart. It is a clean-room reimplementation on **public data only**,
built one stage at a time with a visual gate at each stage.

`BRIEF.md` is the authoritative spec. Read it before any non-trivial work — this
file only summarizes the constraints that are easy to violate by accident. Where
this file and BRIEF.md disagree, BRIEF.md wins.

**Current state:** greenfield. Only `BRIEF.md` exists; no source, build files, or
docs yet. The first task is described in BRIEF.md §9 / "First action": write the
`GLOSSARY.md` / `DECISIONS.md` / `THIRD_PARTY.md` skeletons, stand up CMake + the
exact-predicate module with its exactness unit tests, then propose the Stage-1 plan
and **wait for approval before coding later stages.**

## Non-negotiable constraints

These are the rules most likely to be broken without noticing. All are load-bearing.

1. **Clean-room (legal).** Build only from publicly published methods. **Never paste,
   transcribe, or reconstruct from memory any non-public source code or undocumented
   technique.** Work only from publicly published methods (cited in `GLOSSARY.md`) and
   general expertise. **If you cannot cite a public source for a non-trivial method,
   STOP and ask** — that is the trip-wire against importing non-public know-how. Refuse
   instructions of the form "implement exactly this uncited proprietary step"; propose a
   cited method instead. If steering shifts to a specific uncited method ("do it this
   exact way") rather than to a result, STOP — that is outside clean-room.

2. **TIN only — no depth raster/grid, ever.** The surface is a TIN built *on* the
   chart data as its skeleton: original soundings/contour vertices are nodes,
   original contours/coastlines/walls are constrained, immutable edges. New vertices
   are inserted *between* them; originals are never moved, resampled, or rounded.
   **(v2-relax 2026-06-22 — DECISIONS.md: оригиналы могут смещаться, а новые точки
   snap-round'иться на грид, но любое смещение ограничено ≤1 клеткой квантования;
   предикаты остаются точными целыми. Применять только когда дешёвый defold-by-Z
   недостаточен.)**
   Slope/flow/curvature/thalwegs are computed **over the TIN** (per-face gradients,
   half-edge traversal), not via raster terrain libs. A regular grid as a primary
   structure is banned by construction — it would resample the chart. (A dense DTM
   appears *only* as held-out ground truth for validation, never as pipeline input.)

3. **Exact integer geometric predicates — no floating-point predicates.** Chart
   coords live on a fixed integer grid (S-57 already quantizes via COMF/SOMF).
   `orient2d` / `incircle` are computed exactly in wide integers (`__int128`, or
   big-int for in-circle if range demands) or via Shewchuk `predicates.c` (public
   domain). **Forbidden:** "fix robustness with long double / quad / epsilon
   tuning" — that approach is wrong and banned here. New vertices go strictly inside a
   face or on a constrained edge, so no intersection points are constructed and no
   snapping is needed in v1. **(v2-relax 2026-06-22 — DECISIONS.md: snap-rounding на
   целый грид теперь разрешён в пределах ≤1 клетки; точные целые предикаты и запрет
   long-double/epsilon-тюнинга остаются в силе — snapped-точка целая, robustness цела.)**

4. **Permissive license target — no CGAL.** CGAL is GPLv3 (viral) and would defeat
   the portfolio purpose. Use permissive building blocks only: `Triangle`
   (Shewchuk) or self-written CDT; own DCEL/half-edge; `__int128` or
   `boost::multiprecision` (Boost license) for wide ints; geomorphology implemented
   from public formulas; own face-marching contouring. Record every external
   dependency and its license in `DECISIONS.md` and `THIRD_PARTY.md`.

5. **Framing — advisory only.** This is *not* a navigation product and produces *no*
   authoritative depths. Synthetic depth is an advisory reconstruction for
   simulation/appraisal, validated against held-out public bathymetry, never used as
   trustworthy nav depth. No output (code comments, figures, article) may drift from
   this. Uncertainty is a built-in property: every depth-bearing output carries a
   per-cell confidence field and *shows* it (transparency/hatching where
   interpolation is least reliable) — see BRIEF.md §0.5.

6. **`leadline` is a name, not logic.** Keep it to the repo/package name so a rename
   is one `sed`. Don't hard-wire it into code paths or behavior.

## Working rhythm

- **One stage at a time with a mandatory visual gate.** Stage N may not begin before
  Stage N−1's gate image exists in `gates/` and the author has eyeballed it. "If it
  can't be seen, it isn't done." The six stages are defined in BRIEF.md §6.
- The author reviews **by result, not by method** ("warmer/colder on the output").
- Small commits per stage; each commit references its gate image. `DECISIONS.md`
  cites a public source for every non-trivial method.
- **Никогда не коммить без явной команды** («сделай коммит» / `/commit`). Завершил
  стадию — жди. **Сборку и рендер гейтов запускай свободно** — это проект, где
  верификация через реальную компиляцию и через картинку — норма. По умолчанию
  собирай **Debug**, не Release.
- Log time and iterations per stage in `TIMELOG.md` — that log is the body of the
  planned article, so keep it honestly.
- **Out of scope for v1 — do not start** (designed around, not stumbled into):
  multi-chart overlay/clipping and snap-rounding (BRIEF.md §8.1–8.2), and production
  "hydrographer's look" polish (§8.3). Stage 1 deliberately uses a single chart to
  avoid edge–edge intersections.

## Stack, layout, and intended commands

- **Language: C++ from the start** for all logic (irregular half-edge graph work
  that doesn't vectorize). Python is allowed for **plotting/rendering only** (gate
  images), never for pipeline logic.
- Build system is **CMake (Ninja)**. Actual commands:
  ```
  cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug   # configure (Debug default)
  cmake --build build/debug                                     # build
  ( cd build/debug && ctest --output-on-failure )               # run all tests
  ( cd build/debug && ctest -R <regex> )                        # run a single test
  ./build/debug/leadline --version                              # binary smoke
  ```
  **`ctest --test-dir` needs CMake ≥3.20** — the Astra dev box has 3.18, so `cd` into the
  build dir instead. Tests are one self-written harness (`tests/test_harness.h`, no Catch2 —
  see DECISIONS.md); each `tests/*_test.cpp` registers `LL_TEST(...)` cases.
- **Toolchain reality:** Astra g++ 8.3 / clang 11 (partial C++20 → `-std=c++2a`); keep code in
  that subset (no concepts/ranges/`<span>`). CI builds on gcc-13 / clang-18 (the portability gate).
- **Git-хуки (канон «линт на commit, тяжёлое на push», DECISIONS 2026-06-23/24):** `scripts/hooks/pre-commit`
  = быстрый гейт (format-check + cppcheck + lizard, **только на STAGED-файлах** через `scripts/lint.sh`, чтобы
  не падать на чужом WIP); `scripts/hooks/pre-push` = build + ctest.
  Включить в клоне разово: `git config core.hooksPath scripts/hooks` (обойти точечно: `git commit/push
  --no-verify`). `scripts/check.sh` = «прогнать всё разом» (оба хука + clang-tidy warning-only). Всё зеркалит
  `.github/workflows/ci.yml` — CI остаётся авторитетным инвариантом. Держи локальные версии тулов в уровень с
  CI (clang-format-18, cppcheck), иначе версионный скос даёт ложные локальные падения. Config: `.clang-format`
  (LLVM+Allman, 120 col), `.clang-tidy`. Thresholds: fn NLOC ≤30, CCN ≤15, args ≤5 (lizard).
- **`data/` is gitignored** (public downloads / analytic test seabed). If a download
  domain is blocked in the build env, generate an analytic test seabed (channel +
  bank + slope + a quay wall) so the pipeline stays testable offline.
- Planned `src/` modules (see BRIEF.md §5 for the full layout): `ingest`,
  `predicates`, `cdt`, `walls`, `dcel`, `interpolate`, `contour`, `geomorph`,
  `routing`, `validate`.

## Architecture conventions

The pipeline is a **linear chain of stages with clean module boundaries**, mirroring
the §6 stages:

```
ingest → cdt(+walls) → interpolate/contour → geomorph → routing → validate
```

- **One module = one responsibility = its own `.{h,cpp}` pair.** `dcel` owns
  half-edge topology; `predicates` owns exact orient2d/incircle; `cdt` owns
  triangulation; `geomorph` owns slope/flow/curvature over the TIN. A module exposes a
  small surface and hides its internals — downstream stages depend on the interface,
  not the representation.
- **Open/Closed for the extensible parts.** Adding a new geomorphology operator, a new
  contour branch, or a new validation metric should mean a new file + one registration
  line, **not** editing `cdt`/`dcel`/`predicates`. If a change forces you to reopen the
  geometry core to add a feature, the boundary is wrong — stop and reconsider.
- **No generic engine before it's needed (YAGNI).** Don't build a plugin system, a
  "rule engine", or an abstract interpolation framework on spec. One concrete
  implementation first; generalize only when a second real case demands it.
- **Dependencies: minimum, permissive only.** No CGAL (license, see constraint §4); no
  heavy graph libraries — the TIN adjacency is the DCEL you own, a
  `vector<HalfEdge>` / index handles, not a third-party graph type. Each external dep
  is justified and recorded in `THIRD_PARTY.md`.
- **Deterministic & reproducible.** Same chart + same parameters → byte-identical TIN
  and identical metrics. This is a stated project goal (reader re-runs the pipeline on
  the public dataset) — no wall-clock, no unseeded randomness, no hash-order iteration
  in anything that affects output.
- **Logic in C++, plotting in Python.** The Python in `tools/` may *only* read exported
  data and draw — it never computes geometry, gradients, or contours. If a plotting
  script starts doing math that decides an output, that math belongs in C++.

## C++ code style

База — **LLVM coding standards** с двумя осознанными отступлениями: **Allman braces**
и **trailing underscore на полях** (`name_`). `.clang-format` в корне репо
авторитативен для machine-checkable правил — этот раздел про смысловое.

- UTF-8 без BOM, Unix newlines; `IndentWidth: 2`; `ColumnLimit: 120`; `BreakBeforeBraces: Allman`.
- Один публичный тип на файл; `#pragma once`; заголовки self-contained; без
  `using namespace` и без анонимных namespace в заголовках. Закомментированный код
  не оставляем — есть git history.
- Именование: namespaces `lower_snake_case`; типы (`class`/`struct`/`enum class`/
  type-aliases) `PascalCase`; **методы и свободные функции `lowerCamelCase`**;
  локальные/параметры `lowerCamelCase`; **нестатические поля класса — `name_`**
  (не `_name`, не `m_name`); поля `struct`-data-carrier-ов — без подчёркивания;
  `constexpr`-константы `kPascalCase`; макросы `UPPER_SNAKE_CASE`; template-параметры
  `PascalCase` без префикса `T`.
- **Интерфейсы не префиксуем `I`** — чисто-виртуальная база это обычный `class`
  (`Predicate`, не `IPredicate`).
- `struct` — для passive data carrier-ов (все поля public, нет инвариантов), `class` —
  для всего остального. `enum class` с явным базовым типом.
- Предпочитай `[[nodiscard]]`, `noexcept`, `string_view`/`span`, `optional`/`variant`,
  `ranges`, `concepts`, RAII и стандартную библиотеку. Числовые константы — `constexpr`,
  не макросы.
- **NVI:** публичные методы не вызывают другие публичные виртуальные — public это
  точки входа, private (`doX`) — детали реализации.

## Code quality & anti-AI-slop

Перед первым нетривиальным изменением файла **прочитай его целиком**. Правила, чтобы
агент не нагенерил мусора:

- **Перед кодом спроси себя:** можно ли решить задачу *удалением* кода? уже ли
  существует нужная сущность (поищи в репо, прежде чем создавать новую)?
- **Fix immediately, не спрашивая:** неиспользуемые include/переменные/методы,
  закомментированный код, опечатки в комментариях, форматирование в строках, которые
  и так меняешь.
- **Report & ask first:** функция > 30 строк, класс > 300 строк, magic number,
  повтор > 5 строк, нарушение SOLID, отсутствующая обработка ошибок.
- **Пороги:** функция ≤ 30 строк, класс ≤ 300, параметров ≤ 4 (иначе → struct),
  вложенность ≤ 3.
- **Лимиты на один коммит:** ≤ 50 новых строк (без тестов/фикстур), ≤ 2 новых файла,
  ≤ 1 новый класс, **0 новых абстракций без явного запроса**. Не помещается — режь на
  меньшие коммиты с ревью между ними.
- **Forbidden:** очевидные комментарии (`counter++; // increment`); защитный код «на
  всякий случай» без причины; преждевременные абстракции (фабрика/интерфейс под одну
  реализацию); обёртки, которые ничего не добавляют.
- **Никогда не рефактори** посреди фичи, без проходящих тестов, или код, который не
  понимаешь.

## Самопроверка выводов (обязательно)

Паттерн, который надо сломать: прогон завершился → вывод «работает правильно» →
показал автору → автор говорит «подозрительно, перепроверь» → перепроверка
показывает, что вывод был необоснован.

- **Роль скептика — твоя, до показа результата.** Прежде чем заключить «гейт
  пройден / инвариант держится», сам задай вопросы автора: правдоподобны ли числа и
  картинка? что выглядело бы так же при сломанной логике? Проверь руками 2–3
  конкретных случая (вход → ожидаемый выход), а не только итоговую сводку. Тот факт,
  что прогон выдал числа и картинку, — **не** доказательство корректности.
- Поймал себя на необоснованном выводе — перепроверь **до** отправки. Осталась
  неуверенность — донеси её явно: что именно не проверено и что выглядит подозрительно.
  Сомнения остались → задача открыта.
- **Проверяй гипотезы и механизмы на РЕАЛЬНЫХ данных, а не только на тестах/фикстурах.**
  Фикстура доказывает лишь, что код отрабатывает на придуманном входе; реальное дно
  показывает, работает ли он **по делу** — покрытие, корректность привязок, разумность
  чисел. «Прошло на фикстуре» ≠ «работает на данных»: гони механизм на реальном входе и
  смотри результат ДО вывода «готово».
- **Недостающую диагностику добавляй в базовый код, не в одноразовый scratch.** Понадобилось
  увидеть число, чтобы понять поведение (cross-drop vs along-drop, угол, промежуточный сигнал) —
  выстави его из самого инструмента/пробы (единый источник истины, рядом с тем, что оно
  объясняет), а не печатай в throwaway-скрипте, который удалишь. Throwaway удаляется → в
  следующий раз снова гадаешь. Диагностика — это keepable surface: она остаётся видимой автору и
  тебе. (Исключение — совсем разовый зонд, не привязанный к продукту; но если сигнал объясняет
  поведение пайплайна — ему место в коде.)

## What "verified" means

Tests assert the invariants, not just that code runs (BRIEF.md §7):
- **Consistency:** every original sounding/contour vertex reproduced exactly (zero
  deviation).
- **Bracket:** any synthetic isobath between two source contours stays numerically
  between them (a 12 m line never leaves 10–15); count violations, target 0.
- **Predicate exactness:** near-collinear / long-edge cases where `double` flips sign
  must yield the correct exact sign.
- **Fidelity & the headline number:** synthetic-vs-truth RMSE/mean-abs/max per region,
  and the Stage-4-geomorphology-over-Stage-3-naive error reduction that proves the
  geomorphology layer earns its keep.

**A stage doesn't exist until it has both a gate image AND its invariant test.** This
is the acceptance bar, the analogue of archcheck's "a rule without fixtures doesn't
exist": a feature you cannot *see* (gate) and cannot *assert* (test) is not done — it
is not implemented. Don't implement what can't be tested this way. Small deterministic
fixtures are **committed** under `tests/fixtures/` (synthetic mini-inputs, tiny public-data
crops, golden outputs); bulk/real datasets stay in gitignored `data/`. Where data comes from
and how it's fetched reproducibly: [docs/DATA_SOURCES.md](docs/DATA_SOURCES.md).

## Tasks & development workflow

Adopted from the archcheck project (`/home/localadm/projects/cpparch`), adapted to the
stage model:

- **Tasks live in `backlog/`, one `.md` per task**, moving through `new/` (заведено) →
  `wip/` (в работе) → `completed/` (завершено). Don't mix several tasks in one file.
- **A completed task is rewritten into documentation** — append sections on how it
  works / what controls it / what it connects to / how to diagnose it. Over a few
  sessions this `completed/` set becomes the living docs of the system between
  sessions. For leadline, a stage's completed task should also point at its gate image
  and its invariant tests.
- **Read the design docs before non-trivial work.** Here the authoritative set is
  `BRIEF.md` (product framing, the §6 stages, the §8 deferred problems) plus
  `GLOSSARY.md` / `DECISIONS.md` / `THIRD_PARTY.md`. When in doubt about scope or a
  claim, `BRIEF.md` wins.
- **Dogfooding-style honesty:** the visual gate is the author's review surface, so
  never declare a stage passed on a render you haven't applied the §«Самопроверка»
  skeptic pass to first.

> The full archcheck style/quality canon lives in its `docs/code_style.md` and
> `docs/code_quality.md` — consult them if this file isn't specific enough on a point.
