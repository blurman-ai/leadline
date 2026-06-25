# 100 — Agent geometry inspection harness

- Стадия: 4 / validate
- Модуль: VALIDATE / GEOMORPH / PROBE
- Сложность: medium
- Статус: completed v1 (2026-06-25) — harness end-to-end; 6c→#103, PNG (Стадия 8) отложен
- Открыто: 2026-06-24
- Дата старта: 2026-06-25
- Завершено: 2026-06-25
- Спека: compact + PATCH P1–P6 (применён 2026-06-25; план и as-built — в конце файла)
- Зависит от: 085 (probe viewer), 095 (честный sparse-вход), 096 (quality budgets), 089 (feature facade)
- Блокирует: 089, 090, 098

## Задача

Сделать harness, который после каждого небольшого изменения geomorph-алгоритма экспортирует диагностический пакет по изменённой геометрии, чтобы агент мог сам найти мусор до открытия viewer.

Harness не должен быть финальным oracle.  
Он должен дать агенту достаточно данных, чтобы обнаружить очевидные ошибки:

- `Bank` на искусственной границе сцены;
- `Channel` на стенке канала вместо `Slope/Unknown`;
- spike после вставки точки;
- морщины из-за скачка нормали;
- tiny / one-face label component;
- label на стенке, пирсе, рамке или fan triangulation artifact;
- label, который повторяет артефакт входных данных, а не форму дна.

## Рабочий цикл агента

Агент должен работать маленькими шагами.

```text
small geomorph step
        ↓
export inspection package
        ↓
agent reads package
        ↓
agent writes findings
        ↓
if finding is bad: fix code
        ↓
repeat
        ↓
viewer only after inspection
```

Один шаг — это одно локальное изменение:

- одна вставка точки или один класс вставок;
- один rebuild fan strategy;
- одно изменение normal smoothing;
- один filter для `Bank`;
- один filter для `Channel`;
- одно изменение классификации `Slope/Channel`;
- один post-process для connected components;
- один threshold/heuristic change.

Не батчить несколько unrelated изменений до inspection.

## Что реализовать

Добавить:

```text
src/validate/geometry_inspection_export.{h,cpp}
src/validate/geometry_inspection_case.{h,cpp}
tools/geometry_inspection_export.cpp
tests/geometry_inspection_export_test.cpp
```

Команда:

```text
./build/geometry_inspection_export --run-id <run_id> --hypothesis current_089 --max-cases 30
```

`--emit-png` по умолчанию **false** — PNG не входит в обычный inspection package (см. «## PNG (по запросу)»).

## Выбор inspection cases

Не экспортировать всю сцену. Выбирать top-N мест, где вероятен мусор:

- changed labels;
- new labels;
- inserted vertices;
- changed faces;
- small label components;
- labels near scene boundary;
- labels near wall / pier / dry area;
- large normal jump;
- local z spike candidate;
- `Channel` component covering side wall;
- `Bank` component near frame;
- labels on fan triangulation near wall;
- components with unusual shape or elongation.

## Артефакты

Для каждого case создать:

```text
build/audit/<run_id>/inspection/case_0001.md
build/audit/<run_id>/inspection/case_0001_profile_across.csv
build/audit/<run_id>/inspection/case_0001_profile_along.csv
build/audit/<run_id>/inspection/case_0001_component.json
build/audit/<run_id>/inspection/case_0001_diff.json
build/audit/<run_id>/inspection/case_0001_topdown.png   # optional
```

Общий индекс:

```text
build/audit/<run_id>/inspection/inspection_cases.jsonl
```

## Формат inspection_cases.jsonl

```json
{
  "case_id": "case_0001",
  "reason_for_selection": ["new_label", "near_domain_frame", "small_component"],
  "entity": "face:18291",
  "predicted_label": "Bank",
  "centroid": [123.4, 456.7, -8.2],
  "bbox": [120.0, 450.0, 130.0, 460.0],
  "artifacts": {
    "markdown": "case_0001.md",
    "profile_across_csv": "case_0001_profile_across.csv",
    "profile_along_csv": "case_0001_profile_along.csv",
    "component_json": "case_0001_component.json",
    "diff_json": "case_0001_diff.json",
    "topdown_png": "case_0001_topdown.png"
  }
}
```

## Markdown case

Каждый `case_XXXX.md` должен быть коротким и читаемым.

Минимальное содержание:

```md
# Inspection case 0001

## Why selected

- new label
- near domain frame
- small component

## Entity

face 18291

## Local context

Centroid: x=123.4, y=456.7, z=-8.2
Distance to scene boundary: 0.12 m
Distance to chart wall: 18.4 m
Distance to source contour: 0.8 m
Component size: 4 faces
Component touches boundary: yes
Component alignment: rectangular_frame
Changed by last operation: yes
New local maximum: yes
Max normal angle jump in 2-ring: 41 deg

## Cross-section summary

z profile:

-9.8, -9.6, -8.2, -9.5, -9.8

shape: isolated_spike
center_role: local_maximum
continuity: one_face_wide

## Question

Что это за форма дна? Классифицируй по словарю: Bank / Channel / Slope / Wall / Unknown.

## Reveal — открыть ТОЛЬКО после суждения (P6.2)

Predicted label (geomorph): Bank
Hypothesis: current_089
```

**Audit-first:** каждый summary-токен (`shape`, `center_role`, `spike`) печатать **рядом с сырыми
числами**, из которых он выведен (z-профиль уже в CSV). Токен не существует без сырья под ним —
иначе мис-суммаризация профиля незаметна.

## Cross-section CSV

Минимум два профиля:

- across local gradient / contour;
- along local feature direction / contour.

Колонки:

```text
sample_index,x,y,z_before,z_after,distance_from_center,label,slope,curvature_approx
```

Если направление неизвестно, явно указать `direction=unknown`.

## Component summary

```json
{
  "component_id": 17,
  "label": "Bank",
  "faces": 4,
  "bbox": [120.0, 450.0, 130.0, 460.0],
  "touches_domain_frame": true,
  "touches_wall": false,
  "elongation": 6.2,
  "one_face_wide": true,
  "alignment": "rectangular_frame",
  "appeared_after_operation": true
}
```

## Diff summary

```json
{
  "operation": "insert_vertex",
  "source_entity": "edge:12091",
  "created_vertices": ["vertex:99120"],
  "changed_faces": ["face:18291", "face:18292"],
  "changed_labels": ["face:18291"],
  "max_z_delta": 1.22,
  "max_normal_angle_delta_deg": 41.0,
  "outside_expected_locality": false
}
```

## PNG (по запросу, не по умолчанию)

PNG генерится только когда числовой пакет дал неоднозначный ответ по конкретному кейсу.
Цикл: агент читает числа → если решить нельзя → запускает PNG **для одного case_id** →
смотрит → решает.

```text
./build/geometry_inspection_export --run-id <run_id> --case case_0007 --emit-png true
```

PNG никогда не генерится для всей пачки сразу. Числа — основной носитель, PNG — точечный
добор контекста на `unclear`. Содержимое (height/shaded surface, label overlay, highlighted
entity + component, source contours, wall/pier/frame overlay, cross-section line) рисует
Python-скрипт из дампленных C++ данных (логика в C++, рисование в Python — CLAUDE.md).

## Findings

После чтения inspection package агент создаёт:

```text
build/audit/<run_id>/inspection/findings.md
build/audit/<run_id>/inspection/findings.jsonl
```

Формат JSONL:

```json
{
  "case_id": "case_0001",
  "entity": "face:18291",
  "severity": "bad",
  "summary": "Bank label follows the artificial scene boundary.",
  "evidence": [
    "component touches domain frame",
    "component is 4 faces, one-face-wide",
    "cross-section is one-sided spike, not a relief shoulder"
  ]
}
```

Допустимые `severity`:

```text
bad
suspicious
unclear
ok
```

`summary` и `evidence` — свободный текст. `finding_type` (enum), `suggested_fix`,
`future_deterministic_check_candidate` **не тащим**: созревший повторяющийся finding → отдельная
задача после #100, не payload здесь.

`findings` — это не gate и не proof. Это рабочий отчёт агента о том, что он увидел.

## Изоляция контекста проверки (P6)

Если пакет читает тот же агент, что писал geomorph-код и строил гипотезу, он смотрит на кейс
зная «я вставил там точку, я ждал `Bank`» — это подтверждение, не проверка: контекст генерации
заражает ревью. Проверяющий должен читать пакет как чужой — только геометрия, без истории и без
ожидаемого ответа до суждения.

**6.1 Findings пишет свежий reviewer-агент, не основной.** Отдельная под-задача с чистым
контекстом. Вход — ТОЛЬКО: `inspection_cases.jsonl`, выбранные `case_XXXX.md`, словарь классов
(`Bank/Channel/Slope/Wall/Unknown` с определениями). Никакой истории geomorph-шага, гипотезы,
диффа кода. В Claude Code — отдельный sub-agent / Task: он не видит контекст родителя по построению.

> Workflow: inspection package пишет основной агент; findings пишет свежий reviewer-агент,
> которому НЕ передаётся контекст генерации.

**6.2 Пакет самодостаточен и без намерения.** Шапка кейса нейтральна: геометрия (профиль,
расстояния, компонента) + вопрос «что это за форма?». `predicted_label` / `hypothesis` /
«label appeared after insertion» — в секции Reveal В КОНЦЕ md, после суждения, не в шапке.
Геом-факты (расстояние до рамки, размер компоненты, форма профиля) остаются — это улики, не намерение.

**6.3 Blind-режим (опционально).** Флаг `--blind`: reviewer сначала видит только геометрию +
вопрос, без `predicted_label`; классифицирует вслепую; затем ему показывают предсказание geomorph —
**расхождение = находка**. Дороже; включать, только если агент всё равно подыгрывает предсказанию.

## Что экспортируется всегда

Фиксированный набор (всё дёшево — считаем без запроса, без per-case `requested_exports`):

- cross-section across + along (CSV);
- нормали в k-ring (before/after);
- расстояния до рамки / стены / пирса / source-контура;
- component summary;
- before/after diff.

Если систематически чего-то не хватает — поле добавляется в экспортёр руками, один раз
(Claude Code работает в репо и просто дописывает), а не по per-case запросу LLM.

## Smoke checks (обязательный pre-gate)

Hard checks перед генерацией пакета — **не optional**. Дёшево, должны падать ДО пакета:

- NaN / Inf coordinates;
- degenerate triangles (точный `orient2d`, не float-эпсилон);
- missing vertex references;
- source vertex moved (нарушение clean-room §2 — оригиналы неподвижны).

Если smoke check падает, пакет не генерится — агент чинит до inspection.

Предметные ошибки вроде `Bank on frame` или `Channel on side slope` остаются findings, а не заранее заданные hard rules.

## Калибровка дескрипторов (обязательно, до доверия пакету)

`shape` / `center_role` / `spike` проверяются на сценах с аналитически известной истиной
**ДО** того, как пакет уходит агенту. Расхождение дескриптора с истиной (вне tol) = hard fail
экспортёра, прогон падает до агента. (Самый частый провал проекта — «метрика решает», дважды
неверная метрика → неверный вывод; калибровка закрывает это.)

Минимальный калибровочный набор:

- `CALIB_CHANNEL` — синтетический канал, ось известна. Грань на оси обязана дать
  `center_role=local_minimum`, `shape(across)=trough`; грань ~7 м от оси —
  `center_role=side_slope`, `shape=monotonic_slope`.
- `CALIB_BANK_FRAME` — синтетический спайк на прямоугольной рамке. Обязан дать
  `shape ∈ {isolated_spike, one_sided_edge}`, `touches_frame=true`.

Эти таблицы — ассерты в тестах. Дескриптор ≠ истина → экспортёр сломан.

## Tests

Добавить `tests/geometry_inspection_export_test.cpp`.

Покрыть:

- stable case id generation;
- top-N case selection;
- markdown case export (summary-токены рядом с сырьём);
- `inspection_cases.jsonl` export;
- cross-section CSV export;
- component JSON export;
- diff JSON export;
- дескриптор-калибровка `CALIB_CHANNEL` / `CALIB_BANK_FRAME` зелёная (иначе hard fail);
- smoke pre-gate ловит NaN / degenerate / missing-ref / moved-source;
- single-case PNG path registration по `--case <id> --emit-png`.

Не тестировать “правильность вывода агента” unit-тестом.  
Тестируется только генерация диагностического пакета.

## Acceptance / DoD

- `./build/geometry_inspection_export --run-id <run_id> --hypothesis current_089 --max-cases 30` создаёт diagnostic package.

- Smoke pre-gate зелёный (NaN / degenerate / missing-ref / moved-source), иначе пакет не генерится.

- Дескриптор-калибровка `CALIB_CHANNEL` / `CALIB_BANK_FRAME` зелёная, иначе hard fail экспортёра.

- Для каждого case есть:
  - `case_XXXX.md` (summary-токены рядом с сырьём);
  - запись в `inspection_cases.jsonl`;
  - component summary;
  - before/after diff;
  - cross-section across + along (CSV);
  - PNG — только по `--case <id> --emit-png` (по умолчанию off).

- Агент создаёт `findings.md` + `findings.jsonl`.

- Findings содержат: case id, entity id, severity (`bad/suspicious/unclear/ok`), summary, evidence.
  (Без `finding_type` / `suggested_fix` / `future_check`.)

- В workflow зафиксировано:
  - no viewer-first debugging;
  - after each small geomorph step, generate inspection package;
  - inspection package пишет основной агент; **findings пишет свежий reviewer-агент** без контекста генерации (sub-agent / Task) — P6.1;
  - шапка кейса нейтральна: `predicted_label` / `hypothesis` — в Reveal после суждения, не до (P6.2); опц. `--blind` (P6.3);
  - agent must inspect top-N cases and write findings before opening viewer as final sanity-check;
  - if findings contain `bad`, agent fixes code before continuing.

## Non-goals

- Не делать `self_review.jsonl`.
- Не делать `review_gate`.
- Не делать quarantine / approved layers.
- Не делать deterministic domain checks главным механизмом.
- Не делать confidence.
- Не делать automatic law-mining.
- Не доказывать правильность всей геометрии.
- Не заменять human viewer полностью.
- Не делать full Geomorphons classifier.
- Не тюнить финальные пороги 089.
- Не тащить validate/probe код в production geomorph path.

## После этой задачи

Если один и тот же finding повторяется несколько раз, его можно позже превратить в deterministic check.

Пример:

```text
finding:
  Bank follows domain frame

future check:
  no Bank within 1m of domain frame unless source-supported
```

Это не часть `#100`.

`#100` заканчивается на:

```text
inspection package + agent findings report
```

---

# План выполнения (agent-friendly, чекпойнт 2026-06-25)

> Исполнителю (следующая сессия Claude Code): прочитай `BRIEF.md` §6–§8 и этот файл целиком,
> затем иди по стадиям сверху вниз. Решения ниже **зафиксированы — не перерешивай**.
> Коммить только по явной команде автора; каждая стадия — отдельный коммит с ревью между.

## Прогресс (чекпойнт 2026-06-25)

**Сделано (tested — 263 теста зелёные, сборка чистая):**
- Стадия 1 — `label_components` ✓ `061fe7b` (связные компоненты по `BathyFeature` + флаги
  рамки/стены/one-face; 8 тестов).
- Стадия 2 — `geometry_check` smoke pre-gate ✓ `5b43d1b` (NaN/Inf, degenerate через точный
  `orient2d`, non-manifold twin, missing-ref → `Violation` + плоский writer; 7 тестов).
- Стадия 3 — `geometry_snapshot` + diff ✓ `c5b966b` (moved-source §2-guard, created/changed
  faces, `max_z_delta`, outside-locality, insertion-spike; 6 тестов).
- Валидация на реальных ENC до 72k tris ✓ `fe3bd00`, `7755bbf` (JOURNEY: findings + sliver-gap).
- Зафиксировано: `feature_audit` удалён; `feature_label` (089-фасад) — живой, не трогать.

**Следующее:** Стадия 4 — opt-in `InspectionHook` (before/after op, `nullptr` по умолчанию),
далее 5 (case-типы + top-N), 6 (export + калибровка-блокер), 7 (CLI), 8 (PNG по запросу), 9 (док).

## Решения зафиксированы

- Спека = этот компакт-док **+ PATCH P1–P6** (уже вмёржен выше).
- `feature_audit` **удалён** (089-аудит на ground-truth, синтетика-only). `feature_label` (089-фасад)
  — живой, **не трогать**: на нём `src/export/viewer_data.cpp` и `tools/sliver_harm.cpp`.
- Чекер #100 — **ground-truth-free**, новый модуль(и) в `src/validate/`, **отдельно** от feature_audit.
- Запуск: **CLI + opt-in хук** в пайплайне (по умолчанию выключен).
- Diff: **snapshot before→after** вокруг одной geomorph-операции.
- Smoke checks — **обязательный hard pre-gate**. Калибровка дескрипторов (`CALIB_*`) — **acceptance-блокер**.
- PNG — **по запросу одного кейса**, рисует Python.
- Изоляция проверки (P6): findings пишет **свежий reviewer-sub-agent** (чистый контекст), не основной;
  шапка кейса нейтральна (`predicted_label`/`hypothesis` — в Reveal после суждения); опц. `--blind`.

## Жёсткие рамки (CLAUDE.md / BRIEF.md)

- Clean-room §2: оригинальные вершины **неподвижны** — их сдвиг = нарушение, не «изменение».
- Предикаты §3: degenerate / non-manifold через **точный `orient2d`**, без float-эпсилона.
- Non-goal: **ноль кода probe/validate в production geomorph path** — только `validate/` + CLI + nullptr-хук.
- Детерминизм: `run_id` — аргумент (не часы); case-id стабильны; обход DCEL без hash-порядка.
- Лимит коммита: ≤50 строк (без тестов), ≤2 новых файла, ≤1 класс, 0 новых абстракций без запроса.

## Карта модулей (что = где = что читает)

| Файл | Ответственность | Читает |
|---|---|---|
| `src/validate/label_components.{h,cpp}` | связные компоненты по `BathyFeature` + флаги | `Dcel`, `TinField`, `classifyFace` |
| `src/validate/geometry_check.{h,cpp}` | smoke pre-gate + предметные → `vector<Violation>` | mesh, DCEL wall-флаги, рамка `GridSpec`, компоненты |
| `src/validate/geometry_snapshot.{h,cpp}` | `MeshSnapshot` + `diff(before,after)` | две версии `TinField` |
| `src/validate/geometry_inspection_case.{h,cpp}` | типы кейса, стабильный `caseId`, top-N отбор | компоненты + diff + чеки |
| `src/validate/geometry_inspection_export.{h,cpp}` | сборка пакета + дескрипторы + калибровка | всё выше |
| `tools/geometry_inspection_export.cpp` | CLI `--run-id/--hypothesis/--max-cases/--case/--emit-png` | пайплайн через snapshot+hook |
| `tools/render_inspection.py` | top-down PNG из C++-дампа (по запросу) | дамп кейса |

## Стадии (порядок: сначала «90% пользы», потом пакет)

### Стадия 1 — `label_components` ✓ DONE `061fe7b`  ⟶ нужна 2, 5, 6
- [x] Файлы: `src/validate/label_components.{h,cpp}`.
- [x] Core: связные компоненты граней с одинаковым `BathyFeature` по DCEL; на компоненту —
      `faces, bbox, touches_domain_frame, touches_wall, elongation, one_face_wide, alignment`.
- [x] Тест: синтетика → счёт компонент, `one_face_wide`, `touches_domain_frame`.
- [x] Гейт: таблица компонент на реальном тайле, глазами (single-face Bank у рамки виден).

### Стадия 2 — `geometry_check` smoke = hard pre-gate ✓ DONE `5b43d1b`  ⟶ 90% пользы
- [x] Файлы: `src/validate/geometry_check.{h,cpp}`.
- [x] Core: NaN/Inf; degenerate (точный `orient2d`); non-manifold (DCEL); missing vertex ref;
      `Violation{kind,face,x,y,detail}` + плоский writer (id + координаты). Предметное
      (label-on-frame/wall/pier, single-face) — сюда же, но findings-уровень, не hard.
- [x] Тест: меш с каждым дефектом → его violation.
- [x] Гейт: список нарушений на реальном тайле.

### Стадия 3 — `geometry_snapshot` + diff ✓ DONE `c5b966b`
- [x] Файлы: `src/validate/geometry_snapshot.{h,cpp}`.
- [x] Core: `MeshSnapshot` (vertices/triangles/labels); `diff`: moved-source-vertex (**§2-violation**),
      created/changed faces, changed labels, `max_z_delta`, `max_normal_angle_delta`,
      `outside_locality`, insertion-spike.
- [x] Тест: before/after фикстуры → поля diff; сдвиг оригинала пойман.
- [x] Гейт: diff на известной операции, глазами.

### Стадия 4 — opt-in хук
- [ ] Файлы: тонкий `InspectionHook` (before/after op) + 1 точка вызова в драйвере, поле `nullptr` по умолчанию.
- [ ] Тест: хук срабатывает в debug; при `nullptr` поведение пайплайна не меняется.

### Стадия 5 — `geometry_inspection_case` (типы + отбор)
- [ ] Файлы: `src/validate/geometry_inspection_case.{h,cpp}`.
- [ ] Core: `SelectionReason`, `InspectionCase`, стабильный `caseId(i)→"case_0001"`, top-N отбор
      (changed/new labels, small/one-face, near-frame/wall, normal-jump, z-spike, channel-on-sidewall, bank-near-frame).
- [ ] Тест: стабильный id; top-N отбор.

### Стадия 6 — `geometry_inspection_export` + дескрипторы + калибровка (блокер)
- [ ] Файлы: `src/validate/geometry_inspection_export.{h,cpp}`.
- [ ] Core: всегда-набор; дескрипторы `shape/center_role/spike`; **CALIB_CHANNEL + CALIB_BANK_FRAME**
      → hard fail при расхождении; writers `case_XXXX.md` (нейтральная шапка, токены рядом с
      сырьём, `predicted_label`/`hypothesis` в Reveal-секции в конце — P6.2),
      `inspection_cases.jsonl`, `component.json`, `diff.json`, профили CSV.
- [ ] Тест: калибровка зелёная (иначе fail); формы экспорта; rerun обновляет артефакты.
- [ ] Гейт: пакет на реальном тайле + одной операции, проглядеть кейсы.

### Стадия 7 — CLI
- [ ] Файлы: `tools/geometry_inspection_export.cpp` + запись в `CMakeLists.txt`.
- [ ] Core: флаги; `--emit-png` default false; `--case <id> --emit-png true` — single-case; опц. `--blind` (P6.3).
- [ ] Гейт: команда DoD создаёт пакет под `build/audit/<run_id>/inspection/`.

### Стадия 8 — PNG по запросу, Python
- [ ] Файлы: `tools/render_inspection.py` (+ C++ дамп top-down данных одного кейса). Низкий приоритет.
- [ ] Гейт: один PNG, глазами.

### Стадия 9 — workflow-док + findings-схема
- [ ] Только док: no-viewer-first; inspect top-N; findings (минимум); bad→fix;
      **reviewer-изоляция (P6): findings пишет свежий sub-agent без контекста генерации.**
      Переписать #100 в completed-стиль (как работает / чем управляется / как диагностировать), указать гейты и тесты.

## Протокол на каждой стадии
1. Прочитать целиком файлы, которые трогаешь.
2. Ядро: функция ≤30 строк, без новых абстракций.
3. Тест зелёный (`ctest -R <name>`).
4. Гейт-артефакт на **реальном** тайле + скептик-пасс (CLAUDE.md «Самопроверка») до вывода «готово».
5. `/checkpoint`. Коммит — **только по команде автора**.

---

# Как это сделано (as-built, 2026-06-25) — completed v1

Харнесс собран и работает end-to-end. Раздел — живая документация для будущих сессий.

## Поток (CLI `geometry_inspection_export`)
build аналитического меша → **smoke pre-gate (P5)** → **CALIB pre-gate (P2)** → `classifyFace` по граням →
`label_components` → отбор подозрительных кейсов → запись пакета в `build/audit/<run-id>/inspection/`.
Любой pre-gate красный → пакет НЕ генерится.

## Модули (`src/validate/`)
- `label_components` — связные компоненты по `BathyFeature` (смежность `neighborFace` — стоп на стене/границе);
  `componentAt(face)` — компонента в точке. Поля: faces / bbox / touchesFrame / touchesWall / oneFaceWide / elongation.
- `geometry_check` — детерминированный smoke: NaN/Inf, degenerate (**точный `orient2d`==0**), non-manifold (twin),
  missing-ref → плоский список нарушений. Hard pre-gate.
- `geometry_snapshot` — `MeshSnapshot` + `diffSnapshots`: moved-source (**clean-room §2**), created, maxZDelta,
  outsideLocality. Вершинный diff (индексы граней нестабильны при ретриангуляции).
- `geometry_inspection_case` — `selectInspectionCases`: ранжирует компоненты по подозрительности
  (single-face / near-wall / near-frame / small / elongated), стабильные `caseId`.
- `geometry_inspection_export` — writers: `inspection_cases.jsonl`, `case_XXXX.md` (**нейтральная шапка P6.2** —
  predicted_label в Reveal ПОСЛЕ вопроса), `case_XXXX_component.json`.
- `geometry_profile` — `classifyProfile` + `detrendProfile` + CALIB. Это **подсказка**, не судья; авто-классификация
  формы среза переосмысляется в **#103**.

## Чем управляется
CLI: `--run-id <id> --hypothesis <h> --max-cases <n>`. Вывод: `build/audit/<run-id>/inspection/`.
Два hard pre-gate: smoke (P5), дескриптор-CALIB (P2).

## Workflow агента (P6)
small geomorph step → пакет → **findings пишет СВЕЖИЙ reviewer-агент** без контекста генерации (P6.1),
читает нейтральные кейсы (P6.2); формат findings: `case_id / entity / severity (bad|suspicious|unclear|ok) /
summary / evidence` (P4); если `bad` — чинит код; **viewer только финальной проверкой**, не первым шагом.

## Как диагностировать / гейты
- `./build/debug/label_components_dump` — таблица компонент + `smoke:` + `selfdiff:` + top-кейсы на аналитике.
- `./build/debug/geometry_inspection_export --run-id <id>` — пишет пакет, печатает статусы pre-gate.
- `./build/debug/inspect_at --at-world X Y` — замер в точке (seed #103).
- Тесты в `leadline_tests`: `label_components_test`, `geometry_check_test`, `geometry_snapshot_test`,
  `geometry_inspection_case_test`, `geometry_inspection_export_test`, `geometry_profile_test`. lizard/format/cppcheck зелёные.

## Что харнесс уже нашёл (валидация: 27 эксп. + 16-точечный срез)
089-классификатор: ~45–58% компонент single-face (salt-and-pepper шум); `Bank` на причальной стене x=770.
Это дефекты **089** (не харнесса) — он их честно вытащил до viewer.

## Отложено
- **6c** (cross-section в каждый кейс пакета) → **#103** (та же «выдача срезов агенту»).
- **Стадия 8** (PNG по запросу, Python) — optional, не начато.
- **finding A (sliver-gap):** degenerate-чек ловит только точную коллинеарность; тонкие слайверы — нет
  (на аналитике/доступных картах их нет). Калиброванный sliver-чек — позже (P2).

## Файлы / коммиты
S1 `061fe7b` · S2 `5b43d1b` · S3 `c5b966b` · S5 `b046d6e` · S6a `6471def` · S6b `9e8fd8c`+`6ef6f1f` ·
S7 `d17f588` · inspect_at `1b985b9`/`d045af6` · 3-я яма `ade67bc` · валидация `fe3bd00`/`7755bbf`.
