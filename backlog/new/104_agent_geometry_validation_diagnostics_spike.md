# 104 — SPIKE: применимость CAD/mesh validation идей к диагностике #100/#103

- Стадия: 4 / validate
- Модуль: VALIDATE / PROBE / GEOMORPH
- Сложность: medium
- Статус: new
- Открыто: 2026-06-25
- Связано: 100 (inspection harness), 103 (agent section probe), 089 (feature facade), 072/077/080 (sliver/needle)
- Блокирует: уточнение финального scope #103; возможные малые улучшения #100 package

## Цель

Глубоко разобрать, какие идеи из внешних источников по agent/CAD geometry validation и mesh-quality
диагностике **реально добавляют ценность** к #100/#103, а какие уже реализованы, запланированы или не
подходят leadline.

Это **analysis spike**, не фича. Результат — короткий decision-док: брать / не брать / уже есть / позже.
Кодить только после отдельного решения автора.

## Контекст

После анализа задач #100/#103 всплыли внешние аналоги:

- CADSmith: programmatic geometric validation loop для LLM-generated CAD;
- IterCAD: closed-loop generate → verify → refine, survivor-bias-free evaluation;
- CGAL Polygon Mesh Processing: degenerate / needle / cap / non-manifold как разные классы дефектов;
- Triangle/Shewchuk: high-quality triangulation как отдельная цель, не равная “валидная топология”.

Часть идей уже есть в leadline:

- локализация кейса (`face`/`component`, bbox, wall/frame, edge distance);
- numeric-first пакет (`grid.csv`, `normals.csv`, `edges.csv`, `sections.csv`, `meta.txt`);
- PNG-gate как plotting-only поверх тех же данных;
- `edgeDihedral` с `n/a(sliver)` вместо фальшивой метрики;
- smoke-check отдельно от интерпретации формы.

Нужно не дублировать это, а найти **оставшийся полезный минимум**.

## Что проанализировать

1. **Матрица “источник → идея → статус в leadline”.**
   - `already exists`: есть в #100/#103, не заводить задачу.
   - `planned`: уже записано в #103, не дублировать.
   - `useful delta`: малая конкретная добавка.
   - `reject`: не подходит по C2/C3/clean-room или превращает probe в oracle.

2. **Coverage / partial diagnostic.**
   Проверить, чего не хватает в #103 summary/meta:
   - `offmesh_nodes / total_nodes`;
   - `invalid_normals / total_normals`;
   - `dihedral_measured_edges / covered_edges`;
   - `geo_sections_skipped` и причина;
   - `probe_coverage_status = full | partial | weak`.

3. **Mesh-quality summary.**
   Проверить применимость CGAL/Triangle-style сигналов:
   - `min_angle_min`, `min_angle_p05/median`;
   - `edge_ratio_max`;
   - `needle_faces_in_patch`, `cap_faces_in_patch`, `sliver_faces_in_patch`;
   - `sliver_dominated` как качество измерительного окна, **не** вердикт формы.

4. **Статусы вместо вердиктов.**
   Оценить, стоит ли в #103 meta/stdout печатать независимые статусы:
   - `topology_status`;
   - `sampling_status`;
   - `mesh_quality_status`;
   - `interpretation_status=agent_required`.

5. **#100 vs #103 разделение.**
   Проверить, какие из этих сигналов нужны:
   - в #103 raw probe по точке;
   - в #100 inspection package по подозрительным компонентам;
   - в обоих местах через общий helper;
   - нигде.

6. **Проверка против текущего кода.**
   Перед рекомендациями открыть фактические файлы:
   - `src/validate/geometry_check.*`
   - `src/validate/surface_diag.*`
   - `src/validate/section_probe.*`
   - `tools/inspect_at.cpp`
   - `tools/render_probe.py`
   - `backlog/wip/103_agent_section_probe.md`
   - `backlog/completed/100_agent_geometry_inspection_harness_compact.md`

## Deliverable

Создать analysis-док, например:

```text
backlog/new/104_agent_geometry_validation_diagnostics_spike_findings.md
```

Минимальное содержание:

- таблица идей и статусов (`already exists` / `planned` / `useful delta` / `reject`);
- 3–7 конкретных рекомендаций, отсортированных по ценности;
- для каждой рекомендации: где печатать, какие поля, почему это не oracle формы;
- kill-list того, что не делать;
- ссылка на `docs/refs/README.md` → “Agent geometry validation / CAD-loop references (#100/#103)”.

## Acceptance / kill-criterion

Спайк считается полезным, если после него есть **не больше 1–2 малых follow-up задач** или явное решение
“ничего не добавлять, #103 достаточно”. Если анализ разрастается в новый framework, он провален:
надо вернуться к минимальным coverage/mesh-quality сигналам.

## Публичные источники

См. общий справочник:

```text
docs/refs/README.md
```

раздел “Agent geometry validation / CAD-loop references (#100/#103)”.

## НЕ делать

- Не кодить в рамках спайка.
- Не предлагать заново то, что уже есть: локализацию, CSV-first, PNG-gate.
- Не превращать #103 в классификатор формы.
- Не добавлять абсолютные пороги “это банк/канал/мусор”.
- Не вендорить Triangle/CGAL; использовать только как публичные reference-идеи.

---

# Результаты спайка (findings, 2026-06-25)

## TL;DR

Прошёл по источникам, по фактическому коду (`section_probe`, `surface_diag`, `geometry_check`,
`corridor`, `label_components`, `tools/inspect_at.cpp`) и поискал свежие agent/CAD-loop работы.
**Вывод: 90% идей внешних аналогов в leadline уже реализовано** (numeric-first пакет, локализация,
PNG-as-plotting, smoke отдельно от формы, дискриминатор формы в числах = `CorridorProbe`/`ClosureStats`,
sliver-счётчик). Остаётся **один реальный дешёвый delta** → выношу в follow-up и расписываю для Хайку
ниже (**R1**). Второй (**R2**) — отложенный, только если R1 окажется мало. Всё прочее: `already exists`
или `reject`. **Kill-criterion спайка выполнен: 1 follow-up (+1 отложенный), нового framework нет.**

Главный принцип, который findings НЕ нарушают: проба меряет, агент судит форму. Все рекомендации —
статусы о **достоверности измерения** (адекватно ли окно, не sliver ли всё кругом), **никогда** о форме.

## Матрица «источник → идея → статус»

| Источник | Идея | Статус в leadline |
|---|---|---|
| CADSmith (arXiv:2603.26512) | programmatic geometric measurements + два вложенных correction-loop; VLM-judge как holistic-оценка | **already exists** (numeric-first проба + автор/агент-судья). VLM-judge → **reject**: viewer-гейт ([[gate-is-3d-viewer]]) это закрывает, авто-VLM не строим |
| IterCAD (arXiv:2606.13368) | action → executable sandbox → compile/visual feedback → итерация | **already exists**: build → проба → findings → fix (#100 рабочий цикл) |
| CAD-Coder (arXiv:2505.19713) | geometric reward, а не только синтаксис | **already exists**: 089-метка = `CLAIMED`, сверяется по сырым фактам, не по «скомпилировалось» |
| Self-Improving CAD + FEA (arXiv:2605.17448), COSMO-Agent (2605.20190), Physics-in-the-Loop (2605.19717) | физсимуляция (FEA/CAE) как feedback-сигнал | **reject**: в leadline нет физики; truth-loop = held-out батиметрия RMSE (#038/#069), это другой слой, не проба |
| CGAL Polygon Mesh Processing | degenerate / needle / cap / non-manifold — РАЗНЫЕ классы дефектов | degenerate+non-manifold → **already exists** (`geometry_check`). needle/cap split → **useful delta** (R2, отложен) |
| Triangle (Shewchuk) | quality triangulation («нет малых углов») ≠ валидная топология | **partial exists**: `SurfaceDiag.slivers` + `n_sliver` в пробе уже есть. Распределение min-angle по патчу → **useful delta** (R2) |
| Verdict library (Stimpson 2007) | citable формулы: `min-angle`, `edge-ratio`, `radius-ratio`, `aspect` | **reference** для R2. `scaled-Jacobian`/`condition`/`distortion` → **reject** (overkill для 2D-треугольника, YAGNI; min-angle+edge-ratio уже ловят sliver/needle) |
| Sorgente 2023 survey | обзор индикаторов качества меша | **reference**: подтверждает «бери минимальный набор» |
| LLM-agent eval (AutoLibra, LLM-as-judge, trajectory metrics) | индукция метрик из фидбэка / судья-LLM | **reject**: не про геометрию; #100 findings уже свободный текст свежего reviewer-агента (P6) |
| Hausdorff / IoGT mesh-fidelity | сходство с ground-truth | **already planned elsewhere**: это #069 (independent-truth RMSE), не дело пробы; проба ground-truth-free |

## Что в #103 НЕ хватает (ответ на вопросы 2–4 брифа)

Сырьё уже всё есть, но оно **рассыпано** по выводу: off-mesh-узлы видны как `.` в сетке, sliver —
как `n_sliver=33`, пропуск geo-сечений — как строка `geo=skipped`. **Нет единого честного rollup’а
«можно ли вообще доверять этому окну».** Дешёвый агент (тем более Хайку) вынужден сам собирать доверие
из разбросанных чисел — и легко проскакивает классику проекта ([[verify-on-real-data]],
[[worst-case-not-average]]): «числа вышли → форму назвал», хотя окно неадекватно (BANK-1: все рёбра —
sliver, гладкость **неизмерима**, но метку выдать тянет). Это и есть оставшийся полезный минимум.

## Рекомендации (по убыванию ценности)

### R1 — PROBE TRUST: компактный rollup-статус достоверности измерения  ⟵ реальный, расписан для Хайку

**Что:** одна пере-сводка (`coverage = full | partial | weak`) поверх уже собираемых счётчиков +
строка `interpretation_status=agent_required`. Печатается в stdout-сводку и в `meta.txt` рядом с
сырьём, из которого выведена (audit-first, [[diagnostics-into-base-code]]).

- **Где:** `tools/inspect_at.cpp` (вывод) + чистая функция в `src/validate/section_probe.{h,cpp}`
  (там уже живёт тестируемая probe-логика — `probeRegion`/`centralGradient`).
- **Поля** (закрывают вопрос 2 брифа): `onmesh_nodes/total_nodes`, `measured_edges/total_edges`
  (= всего − sliver), `geo_sections_full`, итог `coverage_status`, `interpretation_status`.
- **Почему не oracle:** судит **адекватность окна**, не форму. Отказ классифицировать формы
  закодирован явно (`interpretation_status=agent_required`). Пороги — про измеримость, не про
  «банк/канал». Clean-room-safe (чистые целые счётчики).
- **Стоимость:** дёшево по токенам (1 строка в stdout + ~7 пар в meta), код — один раз (≤50 строк
  + 1 тест-кейс). Подробная спека → секция «## R1 — спека для Хайку».

### R2 — per-patch mesh-quality split (needle/cap + распределение min-angle)  ⟵ useful delta, ОТЛОЖЕН

Только если R1 на реальном тайле окажется мало. Дельта мала: `SurfaceDiag` уже даёт `slivers` и
двугранные углы **глобально**; новое — needle↔cap split (CGAL) и `min_angle_p05/median`,
`edge_ratio_max` **по патчу** (Verdict-формулы). **Не начинать в рамках спайка** — иначе риск раздуть
в «mesh-quality framework» (это failed-критерий спайка). Завести отдельной микро-задачей после R1, если
понадобится.

### R3 — независимые статусы вместо одной слитой сводки (вопрос 4)

Печатать ортогонально и рядом с сырьём: `topology_status` (из `geometry_smokeCheck` по граням патча),
`coverage_status` (= R1), `interpretation_status=agent_required`. **R3 не отдельная задача** — это форма
подачи R1 (см. формат stdout в спеке). `mesh_quality_status` отдельной строкой — только вместе с R2.

## #100 vs #103 (вопрос 5)

- R1 — **в первую очередь в #103** (raw-проба `inspect_at`): там агент решает по точке.
- В #100 тот же rollup полезен **per-case** (кейс на sliver-доминированном/off-mesh патче reviewer
  должен down-weight’ить). → потенциально **общий helper** (`probeTrust` в `section_probe`), который
  зовут оба. **Но не пред-строить:** #100 завершён; бэкпортить в его пакет — отдельный ≤1 follow-up,
  только если реальный #100-кейс этого попросит. Сейчас — общий helper пишем так, чтобы был чистым и
  переиспользуемым, но подключаем только в #103.

## Kill-list (не делать)

- Абсолютные пороги формы («это банк/канал/мусор») — превращают пробу в oracle (C2/C3-дрейф).
- `scaled-Jacobian` / `condition number` / `distortion` (Verdict) — overkill для 2D, YAGNI.
- FEA/физика-в-петле (Self-Improving CAD / COSMO / Physics-in-the-Loop) — нет физики; truth-loop это #069.
- Авто-VLM-судья (CADSmith outer loop) — viewer-гейт уже это закрывает.
- Hausdorff/IoGT — это #069 (vs ground-truth), не проба.
- Не вендорить Verdict/CGAL/Triangle — только публичные формулы.
- Не превращать R2 в общий «mesh-quality framework» (failed-критерий спайка).

## Новые публичные источники

Добавлены 2 строки в `docs/refs/README.md` → «Agent geometry validation / CAD-loop references (#100/#103)»:
**Verdict library (Stimpson 2007)** — citable формулы triangle-quality (нужно по CLAUDE.md §1 для R2);
**Sorgente 2023 survey** — выбор минимального набора метрик. Свежие CAD-loop работы (Self-Improving CAD
2605.17448, COSMO 2605.20190, Physics-in-the-Loop 2605.19717) — в kill-list (физика не подходит), в
справочник не тащил.

---

# R1 — спека для Хайку (PROBE TRUST block)

> Исполнитель: Claude Haiku. Задача **узкая и механическая**. НЕ классифицируй форму, НЕ трогай
> классификатор/коридор, НЕ добавляй пороги формы. Только посчитать счётчики достоверности окна и
> напечатать. Перед кодом прочитай `tools/inspect_at.cpp` и `src/validate/section_probe.{h,cpp}`
> ЦЕЛИКОМ. Коммит — только по команде автора.

## Что делаем

Проба `inspect_at` уже собирает: `Grids.valid` (on-mesh узлы 10×10), `EdgeStats` (`nFree/nContour/nWall/nSliver`),
и флаг — удалось ли снять geo-сечения (возврат `writeSections`/`sampleGeoField`). Добавляем **rollup-статус
достоверности окна** и печатаем его одной строкой + в `meta.txt`. Ничего нового про форму.

## Файлы (трогаем ровно эти)

1. `src/validate/section_probe.h` — добавить `enum class ProbeCoverage`, `struct ProbeTrust`, объявление `probeTrust(...)`.
2. `src/validate/section_probe.cpp` — реализовать `probeTrust(...)` (чистая, только из чисел).
3. `tools/inspect_at.cpp` — посчитать входы, вызвать, напечатать в сводке и записать в `meta.txt`.
4. `tests/section_probe_test.cpp` — 1 тест-кейс `probe_trust` (чистая функция, готовые числа).

Новых файлов — 0. Новых классов — 0 (`ProbeTrust` — passive data carrier, поля без `_`). Новых абстракций — 0.

## Интерфейс (в `section_probe.h`)

```cpp
// Достоверность ИЗМЕРИТЕЛЬНОГО ОКНА пробы (#103/#104 R1) — НЕ про форму дна. Говорит, можно ли вообще
// доверять снятым числам: накрыт ли патч мешем, измеримы ли двугранные углы (не всё ли sliver),
// сняты ли geo-сечения. Форму по-прежнему судит агент (interpretation_status=agent_required).
enum class ProbeCoverage
{
  Full,    // окно адекватно: почти всё on-mesh, geo-сечения есть, рёбра в основном измеримы
  Partial, // частично: часть off-mesh / часть рёбер sliver — числам можно верить с оговоркой
  Weak     // окно неадекватно: много off-mesh ИЛИ все рёбра sliver — форму отсюда НЕ заявлять
};

struct ProbeTrust
{
  int gridValid = 0;          // on-mesh узлов сетки
  int gridTotal = 0;          // всего узлов (kGridN*kGridN = 100)
  int measuredEdges = 0;      // рёбер с реальным двугранным углом (= totalEdges - sliver)
  int totalEdges = 0;         // всего рёбер патча
  bool geoSectionsFull = false;
  ProbeCoverage coverage = ProbeCoverage::Weak;
};

// Чистая, детерминированная: только из счётчиков. Пороги — про ИЗМЕРИМОСТЬ окна, не про форму.
[[nodiscard]] ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges,
                                    bool geoSectionsFull);
```

## Реализация (в `section_probe.cpp`)

Пороги — `constexpr`, подписать комментом «measurement adequacy, NOT shape». Логика ровно такая:

```cpp
ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges, bool geoSectionsFull)
{
  constexpr double kOnMeshWeak = 0.60; // < 60% узлов on-mesh -> окну верить нельзя
  constexpr double kOnMeshFull = 0.95; // >= 95% on-mesh -> покрытие полное
  constexpr double kMeasuredFull = 0.50; // >= 50% рёбер измеримы (не sliver) -> гладкость измерима
  ProbeTrust t{gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull, ProbeCoverage::Partial};
  const double onMesh = gridTotal > 0 ? static_cast<double>(gridValid) / gridTotal : 0.0;
  const double measured = totalEdges > 0 ? static_cast<double>(measuredEdges) / totalEdges : 1.0;
  if (onMesh < kOnMeshWeak || (totalEdges > 0 && measuredEdges == 0))
  {
    t.coverage = ProbeCoverage::Weak; // мало накрытия ИЛИ все рёбра sliver -> измерять нечем
  }
  else if (onMesh >= kOnMeshFull && geoSectionsFull && measured >= kMeasuredFull)
  {
    t.coverage = ProbeCoverage::Full;
  }
  return t; // иначе Partial (дефолт)
}
```

## Подключение (в `tools/inspect_at.cpp`)

`geoSec` известен только после `writeSections`. Поэтому считаем и печатаем trust **в `writeArtifacts`**,
сразу после строки `sections:` (туда же приходит `geoSec`). Это честно: trust зависит от того, легли ли
geo-сечения.

1. В `writeArtifacts(...)`, после `const int geoSec = writeSections(...)`:
   ```cpp
   int gridValid = 0;
   for (char v : pr.g.valid) { gridValid += (v != 0); }
   const int totalEdges = static_cast<int>(pr.edges.size());
   const ProbeTrust trust = probeTrust(gridValid, kGridN * kGridN, totalEdges - pr.r.es.nSliver, totalEdges, geoSec != 0);
   ```
2. Имя статуса — крошечный хелпер рядом с `corridorName`:
   ```cpp
   const char *coverageName(ProbeCoverage c)
   {
     switch (c) { case ProbeCoverage::Full: return "full"; case ProbeCoverage::Weak: return "weak";
                  default: return "partial"; }
   }
   ```
3. Печать (одна строка, рядом с сырьём):
   ```cpp
   std::printf("trust: coverage=%s (on-mesh %d/%d, geo-sections=%s, edges-measured %d/%d)  interpretation_status=agent_required\n",
               coverageName(trust.coverage), trust.gridValid, trust.gridTotal, trust.geoSectionsFull ? "full" : "skipped",
               trust.measuredEdges, trust.totalEdges);
   ```
4. В `writeMeta(...)` (или прямо в `writeArtifacts`, дописав в тот же `meta.txt`) добавить пары:
   ```text
   coverage_status,<full|partial|weak>
   onmesh_nodes,<gridValid>
   total_nodes,100
   measured_edges,<measuredEdges>
   total_edges,<totalEdges>
   geo_sections_full,<0|1>
   interpretation_status,agent_required
   ```
   Проще всего: передать `trust` в `writeMeta` (расширить сигнатуру) ИЛИ дописать блок в `writeArtifacts`
   после `writeMeta(dir, r)` тем же `fopen(..., "a")`. Выбери первый вариант (один writer = один источник истины).

> Порядок вывода: строка `trust:` печатается из `writeArtifacts` (после `sections:`), т.к. зависит от `geoSec`.
> `printSummary` НЕ трогаем — там нет `geoSec`.

## Тест-инвариант (в `tests/section_probe_test.cpp`)

Функция чистая → кормим готовые числа, проверяем enum. Один `LL_TEST(probe_trust)`:

```cpp
LL_TEST(probe_trust)
{
  // полное окно: всё on-mesh, сечения есть, рёбра измеримы
  LL_CHECK(probeTrust(100, 100, 40, 51, true).coverage == ProbeCoverage::Full);
  // weak: < 60% узлов on-mesh
  LL_CHECK(probeTrust(50, 100, 40, 51, true).coverage == ProbeCoverage::Weak);
  // weak: все рёбра sliver (measured == 0), даже если узлы on-mesh (кейс BANK-1)
  LL_CHECK(probeTrust(100, 100, 0, 51, true).coverage == ProbeCoverage::Weak);
  // partial: часть off-mesh / часть рёбер sliver
  LL_CHECK(probeTrust(80, 100, 18, 51, true).coverage == ProbeCoverage::Partial);
  // partial: узлы есть, но geo-сечения не легли -> не Full
  LL_CHECK(probeTrust(100, 100, 40, 51, false).coverage == ProbeCoverage::Partial);
}
```

(Точные имена макросов сверь в `tests/test_harness.h` — `LL_TEST`/`LL_CHECK` по канону репо.)

## Гейт / самопроверка (до вывода «готово»)

1. Собрать Debug, `ctest -R section_probe` зелёный.
2. Прогнать `inspect_at` на 2–3 точках из #103-прогона и **глазами** сверить строку `trust:` с сырьём:
   - канал (566,500): много валидных узлов, есть измеримые free-рёбра → ожидаем `partial`/`full`;
   - BANK-1 (где все рёбра sliver): ожидаем `weak` (это и есть смысл задачи — окно неизмеримо);
   - точка у края меша (часть узлов off-mesh) → `partial`/`weak`.
   Если строка противоречит сетке/счётчикам — **bug, чини до вывода** ([[verify-on-real-data]]).
3. Скептик-пасс: убедись, что `coverage=weak` реально соответствует «здесь форму заявлять нельзя», а не
   просто «мало рёбер». Если сомнение осталось — донеси явно, не пиши «готово».

## Бюджет коммита / рамки

- ≤50 новых строк (без теста), 0 новых файлов, 0 новых классов (`ProbeTrust` — data carrier), 0 новых абстракций.
- Детерминизм: только целые счётчики → байт-в-байт повторяемо.
- НЕ менять: `corridor.*`, `feature_label.*`, классификатор 089, geomorph-путь. Только проба + её тест.
- Стиль: LLVM+Allman, 120 кол., поля data-carrier без `_`. `clang-format`/`cppcheck`/`lizard` зелёные.

## DoD R1

- [ ] `probeTrust(...)` — чистая, в `section_probe.{h,cpp}`; `probe_trust`-тест зелёный.
- [ ] `inspect_at` печатает строку `trust: coverage=…` и пишет 7 полей в `meta.txt`.
- [ ] Прогон на реальной/синтетической точке: `weak` на sliver-доминированном окне, `full`/`partial` на здоровом — сверено глазами.
- [ ] Lint/format/lizard зелёные; коммит ≤50 строк; форму проба по-прежнему НЕ судит.
