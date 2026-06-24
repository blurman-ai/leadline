# 101 — Pre-view self-review gate: не показывать геоморф-мусор до самопроверки агентом

- Стадия: 4 / validate
- Модуль: VALIDATE / GEOMORPH / VIEWER
- Сложность: medium
- Статус: new
- Открыто: 2026-06-24
- Зависит от: 100 (agent-readable geometry review harness)
- Блокирует: 089, 090, 098

## Проблема

После `#100` у нас появляются review cases: текстовые карточки локальной геометрии и классификации, пригодные для чтения агентом.

Но сами по себе карточки ещё ничего не запрещают.

Если viewer продолжает читать сырой classifier output (`labels.json`, `features_current.json`, `viewer_data` напрямую из geomorph), агент всё равно может показывать автору мусор:

- `Bank` на границе сцены;
- `Channel` на стенке канала;
- isolated spike после вставки точки;
- label на wall/pier/domain-frame artifact;
- подозрительные новые labels без самопроверки.

Нужен pre-view gate:

> пока агент не прочитал review cases и не написал structured self-review, результат не может попасть в approved viewer layer.

Главная цель — изменить workflow. Не “сначала показать всё во viewer, потом автор найдёт мусор”, а:

```text
classifier output
        ↓
quarantine
        ↓
review cases
        ↓
agent self-review
        ↓
review gate
        ↓
approved / suspicious / needs_viewer layers
```

## Цель

Сделать обязательный gate между geomorph/classifier output и viewer.

Gate должен:

- требовать `self_review.jsonl` для всех selected review cases;
- отделять plausible results от suspicious/likely_wrong/unclear;
- не позволять сырому classifier output попасть в approved layer;
- экспортировать отдельные audit layers для viewer;
- заставлять агента самому посмотреть на review cases до человека.

## Главный принцип

AI не является enforcement engine.

Agent self-review — это не proof и не истина.

Но workflow должен быть таким:

```text
No self-review → no approved output.
Likely wrong → quarantine/suspicious output.
Unclear → needs_viewer output.
Plausible → approved output, если нет failed deterministic contracts.
```

То есть агент может ошибаться, но не может пропустить обязательную самопроверку.

## Входы

`#101` читает артефакты из `#100`:

```text
build/audit/<run_id>/review_cases.jsonl
build/audit/<run_id>/review_cases/*.md
build/audit/<run_id>/geometry/labels.csv
build/audit/<run_id>/geometry/geometry_diff.json
build/audit/<run_id>/geometry/operation_log.json
```

Дополнительный вход, который должен написать агент:

```text
build/audit/<run_id>/self_review.jsonl
```

Опционально:

```text
build/audit/<run_id>/approved_laws.yaml
build/audit/<run_id>/deterministic_contract_report.json
```

`approved_laws.yaml` — не часть `#101`, но gate должен быть готов учитывать его позже.

## Формат self_review.jsonl

Каждая строка — один JSON object по одному `case_id`.

```json
{
  "case_id": "case_0002",
  "entity": "face:22017",
  "predicted_label": "Channel",
  "verdict": "likely_wrong",
  "expected_label": "Slope",
  "confidence": 0.76,
  "reason": "The face lies on a monotonic side wall of the channel, not on the trough bottom or axis.",
  "suspected_cause": "classifier labels the whole channel corridor as Channel",
  "suggested_debug": [
    "separate channel-axis/bottom detection from channel-side slope",
    "penalize Channel when center_role is side_slope"
  ],
  "needs_viewer": false
}
```

Допустимые `verdict`:

```text
plausible
suspicious
likely_wrong
unclear
needs_human_viewer
```

Допустимые `suspected_cause`:

```text
domain_frame_artifact
wall_artifact
channel_side_slope_mislabeled
isolated_spike
normal_jump
fan_triangulation_artifact
source_contour_artifact
insufficient_local_context
unknown
```

Минимально обязательные поля:

```text
case_id
entity
predicted_label
verdict
reason
needs_viewer
```

## Review prompt для агента

`#101` должен зафиксировать prompt/инструкцию, которую агент использует для self-review.

Смысл:

```text
You are reviewing generated bathymetric geometry before it is shown as an approved viewer layer.

Read each review case.
Do not trust the classifier output.
Use class definitions and local geometry observations.
Return JSONL only.

Mark as:
- plausible: label is geometrically supported;
- suspicious: label may be wrong, but evidence is mixed;
- likely_wrong: label conflicts with local geometry observations;
- unclear: not enough information;
- needs_human_viewer: cannot decide without visual/manual inspection.

Important class distinctions:
- Bank must not be an artificial scene boundary.
- Channel means trough/bottom/axis-like region, not the whole visual channel corridor.
- Channel side wall is usually Slope or Unknown, not Channel.
- Isolated spikes after insertion are not stable geomorphic features.
```

## Review gate logic

Добавить:

```text
src/validate/review_gate.{h,cpp}
tools/review_gate.cpp
```

`review_gate` читает:

```text
review_cases.jsonl
self_review.jsonl
labels.csv
geometry_diff.json
optional deterministic_contract_report.json
```

И пишет:

```text
build/audit/<run_id>/review_gate_report.txt
build/audit/<run_id>/review_gate.json

build/viewer_data/<run_id>/approved_features.json
build/viewer_data/<run_id>/audit_suspicious_features.json
build/viewer_data/<run_id>/audit_likely_wrong_features.json
build/viewer_data/<run_id>/audit_needs_viewer_features.json
build/viewer_data/<run_id>/audit_quarantine_features.json
```

### Gate rules

Жёсткие правила:

```text
if self_review.jsonl is missing:
    fail gate
    export all reviewed features to quarantine

if any review case has no matching self-review:
    fail gate
    export missing cases to quarantine

if verdict == likely_wrong:
    do not export as approved
    export to audit_likely_wrong_features

if verdict == suspicious:
    do not export as approved by default
    export to audit_suspicious_features

if verdict == unclear:
    do not export as approved
    export to audit_needs_viewer_features

if verdict == needs_human_viewer or needs_viewer == true:
    do not export as approved
    export to audit_needs_viewer_features

if deterministic contract failed for entity:
    do not export as approved
    export to audit_likely_wrong_features or audit_quarantine_features

if verdict == plausible and no deterministic contract failed:
    export to approved_features
```

Первый вариант должен быть консервативным: `suspicious` не попадает в approved.

Позже можно добавить budgets/allowlist, но не в первой версии.

## Gate hardening: агент только понижает

Организующий принцип (из JOURNEY: «скептик-гейты спасают»; все развороты дал человек/гейт, не
внутренняя проверка агента): в `approved` пускает **детерминированный контракт**, а не слово агента.
Вердикт агента может только ПОНИЗИТЬ, никогда не поднять сам по себе.

`approved` требует ВСЕ условия:

- `verdict == plausible`;
- present non-empty `falsified_if`;
- НЕ упал ни один deterministic contract;
- probe НЕ пометил `center_role`/`profile_shape` как `unclear` (см. `#100` §3.1).

Любое нарушение → не approved. Это закрывает «self-review — выдача желаемого».

### plausible требует фальсификатор

Расширить схему `self_review.jsonl` полем (обязательным при `plausible`):

```json
"falsified_if": "center_role becomes side_slope or is_local_minimum=false"
```

`plausible` без непустого `falsified_if` → авто-понижение в `suspicious`. Это «подозревай свою
реализацию» (JOURNEY §47) как обязательное поле.

### Адверсариальный проход по plausible

По `plausible`-кейсам агент делает ОДИН проход «найди сильнейшую причину, почему метка НЕВЕРНА».
Нашёл реальную геом. контру → понизить. Один проход (YAGNI), скептик-проход на собственный вердикт.

### Deterministic override = существующие скептик-гейты

`deterministic_contract_report.json` производится прогоном УЖЕ существующих скептик-гейтов (linear
precision, interpolation, аналитический C1, overshoot, containment-guard, prominence+знак κc). Seed-
контракты из вскрытых тупиков:

```text
no_bank_on_domain_frame    : Bank near frame + no source feature → fail
channel_only_at_minimum    : Channel where is_local_minimum=false → fail
no_fan_on_wall             : fan_triangulation_artifact in wall band → fail
no_ridge_in_channel_floor  : ridge/Bank on center_role=local_minimum → fail (§50)
```

Failed contract → override любого `plausible` → likely_wrong/quarantine.

### Routing fixtures (конкретные проверяемые случаи)

Таблица = ассерты `review_gate_test.cpp`. Колонки: вердикт self-review / результат контракта / пометка
probe → ожидаемый layer.

| #   | self_review              | contract   | probe              | expected layer        |
|-----|--------------------------|------------|--------------------|-----------------------|
| F1  | plausible + falsifier    | none failed| ok                 | approved              |
| F2  | plausible, NO falsifier  | none failed| ok                 | suspicious (downgrade)|
| F3  | plausible + falsifier    | FAILED     | ok                 | likely_wrong (override)|
| F4  | plausible + falsifier    | none       | center_role=unclear| needs_viewer (override)|
| F5  | likely_wrong             | —          | —                  | likely_wrong          |
| F6  | suspicious               | —          | —                  | suspicious            |
| F7  | unclear                  | —          | —                  | needs_viewer          |
| F8  | any, needs_viewer=true   | —          | —                  | needs_viewer          |
| F9  | (case без self-review)   | —          | —                  | quarantine + gate fail|
| F10 | self_review.jsonl missing| —          | —                  | all quarantine + fail |

Пример F2 (plausible без фальсификатора → suspicious):

```json
{ "case_id": "case_0002", "entity": "face:22017", "predicted_label": "Channel",
  "verdict": "plausible", "reason": "looks ok", "needs_viewer": false }
```

Пример F3 (plausible, но seed-контракт `channel_only_at_minimum` упал → likely_wrong):

```json
{ "case_id": "case_0002", "entity": "face:22017", "predicted_label": "Channel",
  "verdict": "plausible", "falsified_if": "is_local_minimum=false",
  "reason": "trough bottom", "needs_viewer": false }
```

### approved ≠ shippable

`approved` = «прошёл триаж + детерминированные контракты», НЕ «можно без человека». Viewer метит слой
`approved (pending visual gate)`, пока существующий `gates/*.png` по run-у не подписан. Человеческий
визуальный гейт остаётся финалом (JOURNEY: правду давала картинка).

### gate_calibration.json — ошибка самого гейта

Human-override approved-фичи (или одобрение quarantine) логируется как `gate_miss` /
`gate_false_negative` в `build/audit/<run_id>/gate_calibration.json`. Растут промахи → гейт даёт ложную
уверенность, и это видно.

### Run-level method-smell (диагностика, не порог)

В `review_gate_report.txt` печатать доли за run: `% Channel с center_role!=local_minimum`,
`% Bank-components у рамки`, `% fan_triangulation_artifact у стены`. Это WARNING уровня прогона, НЕ
авто-fail и НЕ tuned threshold (Non-goals). Систематическая доля = методный красный флаг, недоступный
per-case гейту; заодно ловит нормализацию девиации.

## Viewer integration

Viewer не должен напрямую читать сырой classifier output.

После `#101` viewer должен читать только gate output:

```text
approved_features.json
audit_suspicious_features.json
audit_likely_wrong_features.json
audit_needs_viewer_features.json
audit_quarantine_features.json
```

Viewer layers:

```text
features/approved
audit/suspicious
audit/likely_wrong
audit/needs_viewer
audit/quarantine
```

Важно: raw classifier labels можно открыть только как debug layer, не как основной результат.

## Quarantine policy

Любой новый или изменённый label сначала считается quarantine.

Переходы:

```text
quarantine -> approved
quarantine -> suspicious
quarantine -> likely_wrong
quarantine -> needs_viewer
```

Нет прямого пути:

```text
raw classifier output -> approved viewer layer
```

## Примеры self-review

### 1. `Bank` на границе сцены

Input review case:

```text
Predicted label: Bank
distance_to_domain_frame: 0.12 m
component_touches_boundary: true
component_alignment: rectangular_frame
source_feature_nearby: none
profile_shape: one_sided_edge_artifact
appeared_after: vertex_insertion
```

Expected self-review:

```json
{
  "case_id": "case_0001",
  "entity": "face:18291",
  "predicted_label": "Bank",
  "verdict": "likely_wrong",
  "expected_label": "Unknown",
  "confidence": 0.82,
  "reason": "The component follows the artificial domain frame and has no supporting source feature. This is likely a boundary artifact, not a seabed bank.",
  "suspected_cause": "domain_frame_artifact",
  "suggested_debug": [
    "reject Bank near artificial domain frame",
    "check boundary distance before bank scoring"
  ],
  "needs_viewer": false
}
```

### 2. `Channel` на стенке канала

Input review case:

```text
Predicted label: Channel
center_role: side_slope
cross_section_shape: monotonic_slope
is_local_minimum: false
distance_to_channel_axis: 7.4 m
slope_magnitude: high
```

Expected self-review:

```json
{
  "case_id": "case_0002",
  "entity": "face:22017",
  "predicted_label": "Channel",
  "verdict": "likely_wrong",
  "expected_label": "Slope",
  "confidence": 0.76,
  "reason": "The face is on a monotonic side wall of the channel, not on the trough bottom or axis. Slope is more plausible than Channel.",
  "suspected_cause": "channel_side_slope_mislabeled",
  "suggested_debug": [
    "separate channel-axis detection from side-wall classification",
    "do not label side_slope as Channel"
  ],
  "needs_viewer": false
}
```

## CLI

Добавить:

```text
./build/review_gate --run-id <run_id>
```

Опции:

```text
--review-cases build/audit/<run_id>/review_cases.jsonl
--self-review build/audit/<run_id>/self_review.jsonl
--labels build/audit/<run_id>/geometry/labels.csv
--out-audit build/audit/<run_id>
--out-viewer build/viewer_data/<run_id>
--strict
```

В strict mode:

- missing self-review = hard fail;
- invalid JSONL = hard fail;
- unknown verdict = hard fail;
- mismatched case_id/entity = hard fail;
- likely_wrong/suspicious/unclear never approved.

## Tests

Добавить `tests/review_gate_test.cpp`.

Покрыть:

- missing `self_review.jsonl` → all reviewed cases quarantine;
- invalid JSONL → gate fail;
- missing case review → gate fail;
- `plausible` → approved;
- `likely_wrong` → audit_likely_wrong;
- `suspicious` → audit_suspicious;
- `unclear` → audit_needs_viewer;
- `needs_viewer=true` → audit_needs_viewer;
- deterministic failed contract overrides plausible;
- deterministic ordering of exported features;
- routing fixtures F1–F10 (см. Gate hardening): plausible+falsifier→approved; plausible без
  falsifier→suspicious; contract failed→likely_wrong; probe `center_role=unclear`→needs_viewer;
- seed-контракты (no_bank_on_domain_frame / channel_only_at_minimum / no_fan_on_wall /
  no_ridge_in_channel_floor) override plausible;
- `gate_calibration.json` пишется при human-override;
- method-smell доли печатаются в `review_gate_report.txt`.

## Что сделать

1. Добавить schema/parser для `self_review.jsonl`.
2. Добавить `src/validate/review_gate.{h,cpp}`.
3. Добавить `tools/review_gate.cpp`.
4. Реализовать export viewer layers:
   - approved;
   - suspicious;
   - likely_wrong;
   - needs_viewer;
   - quarantine.
5. Обновить viewer/probe integration:
   - viewer читает gate output;
   - raw labels доступны только как debug layer.
6. Добавить agent workflow rule в `AGENTS.md` или аналог:
   - geomorph result is not viewer-ready until self-review and review_gate pass.
7. Добавить тесты `tests/review_gate_test.cpp`.
8. Прогнать на `current_089`.

## Acceptance / DoD

- `./build/review_gate --run-id <run_id>` создаёт:
  - `review_gate_report.txt`;
  - `review_gate.json`;
  - `approved_features.json`;
  - `audit_suspicious_features.json`;
  - `audit_likely_wrong_features.json`;
  - `audit_needs_viewer_features.json`;
  - `audit_quarantine_features.json`.

- Если `self_review.jsonl` отсутствует, approved output пустой, reviewed cases уходят в quarantine, gate report объясняет причину.

- Если case не имеет self-review, approved output пустой или partial-approved запрещён в strict mode.

- `likely_wrong`, `suspicious`, `unclear`, `needs_human_viewer` не попадают в approved.

- Viewer показывает approved/audit layers из gate output, а не сырой classifier output.

- `leadline_tests` покрывает gate routing и deterministic ordering.

- **approved требует ВСЕ**: plausible + non-empty `falsified_if` + no failed contract + probe не
  `unclear`. Routing fixtures F1–F10 зелёные.

- `deterministic_contract_report.json` собран прогоном существующих скептик-гейтов; seed-контракты
  (no_bank_on_domain_frame / channel_only_at_minimum / no_fan_on_wall / no_ridge_in_channel_floor)
  активны и override-ят plausible.

- `approved`-слой во viewer помечен `pending visual gate`, пока `gates/*.png` по run-у не подписан.

- `gate_calibration.json` пишется при human-override; `review_gate_report.txt` печатает method-smell доли.

- В `AGENTS.md` зафиксировано правило:
  - no geomorph hypothesis may be declared viewer-ready until geometry_review produced cases, agent wrote self_review, and review_gate produced approved/audit layers.

## Non-goals

- Не писать local geometry laws.
- Не утверждать, что agent self-review является истиной.
- Не заменять human viewer полностью.
- Не делать automatic human approval.
- Не делать score-based threshold tuning (method-smell — только диагностический WARNING, не порог).
- Не делать больше одного адверсариального прохода по plausible (v1).
- Не вводить budgets/allowlist для suspicious в первой версии — дефолт консервативный.
- Не реализовывать image/multimodal review.
- Не менять сам classifier 089.
- Не тянуть validate/gate код в production geomorph path.

## После этой задачи

Переход к `#102`:

1. Брать `likely_wrong` и `suspicious` cases.
2. Агент предлагает local geometry laws.
3. Human/critic переводит law из `proposed` в `approved`.
4. Deterministic runner исполняет approved laws после каждой итерации.
5. Повторные ошибки ловятся без self-review.
