# 100 — Geometry review gate: агент сам проверяет сгенерированную геометрию до viewer

- Стадия: 4 / validate
- Модуль: VALIDATE / GEOMORPH / PROBE / VIEWER
- Сложность: medium/high
- Статус: revised / merged
- Открыто: 2026-06-24
- Зависит от: 085 (probe viewer), 095 (честный sparse-вход), 096 (quality budgets), 089 (feature facade)
- Блокирует: 089, 090, 098
- Заменяет:
  - старую идею `Unified feature audit harness` как основную задачу;
  - отдельную задачу `Pre-view self-review gate`;
  - теперь это один pipeline: **geometry observation → agent self-review → gate → viewer layers**.

## Решение по merge

Старую задачу про `feature_audit` не выбрасываем полностью, но она больше не является главным направлением.

Из неё оставить только полезные элементы:

- numeric classification report, где есть truth/weak labels;
- confusion / precision / recall / F1;
- deterministic ordering;
- CSV/JSON export;
- regression budgets;
- viewer audit layers для false positives / missed cases.

Но основной механизм теперь другой:

> агент не должен сразу показывать автору сырой classifier output.  
> Сначала код экспортирует геометрию, harness строит agent-readable карточки наблюдений, агент пишет self-review, gate отделяет approved от suspicious, и только после этого viewer получает слои.

## Проблема

Сейчас агент может написать код, который:

- вставляет новые точки;
- перестраивает локальный TIN/fan;
- меняет или сглаживает нормали;
- классифицирует вершины, рёбра или грани как `Bank`, `Channel`, `Slope`, `Wall` и т.д.

После запуска агент фактически не понимает, какую геометрию он получил.

Текущий цикл плохой:

1. агент пишет или меняет алгоритм;
2. код экспортирует результат;
3. автор открывает viewer;
4. автор глазами видит мусор:
   - `Bank` на искусственной границе сцены;
   - `Channel` на стенке канала, где скорее должен быть `Slope`;
   - морщины после вставки точек;
   - одиночные цветные пятна;
   - классификацию артефактов изобаты, стены, fan triangulation или domain frame вместо форм рельефа;
5. автор объясняет проблему агенту;
6. агент тюнит код по текстовому описанию автора.

Это не масштабируется.

Viewer становится главным измерительным прибором. Агент не имеет собственного pre-view контура проверки. В результате автор видит слишком много сырого мусора.

## Почему не хватает обычного validator

Чисто deterministic checks нужны, но они проверяют только нижний уровень:

- mesh не сломан;
- нет NaN;
- нет degenerate triangles;
- исходные вершины не сдвинулись;
- изменения локальны;
- face adjacency валидна.

Но это не отвечает на главный вопрос:

> правильно ли классифицирована локальная форма?

Примеры:

- на границе сцены может быть формальный перепад, но это не `Bank`;
- на стенке канала может быть сильный slope/curvature, но это не `Channel`;
- после вставки точки может появиться локальный пик, но это не реальная форма дна;
- small connected component может быть технически валидным, но семантически быть мусором.

Поэтому нужен не только validator, а **geometry review gate**.

## Цель

Сделать reusable pipeline:

```text
geomorph/classifier output
        ↓
raw geometry export
        ↓
geometry probes
        ↓
agent-readable review cases
        ↓
agent self-review
        ↓
review gate
        ↓
approved / suspicious / likely_wrong / needs_viewer layers
        ↓
viewer
```

Главная цель:

> не показывать автору геоморфологический мусор как основной результат, пока агент сам не прочитал локальные карточки и не классифицировал свои же подозрительные случаи.

Viewer остаётся финальным sanity-check, но не первым oracle.

## Главный принцип

Harness не должен сразу говорить агенту финальное `PASS/FAIL` по смыслу формы.

Сначала он собирает наблюдения:

```text
face is 0.15 m from scene boundary
component touches domain frame
component is aligned with rectangular scene border
component size is 4 faces
profile across component is one-sided
label appeared after vertex insertion
predicted label is Bank
```

Агент читает такую карточку и пишет structured self-review:

```json
{
  "case_id": "case_0001",
  "verdict": "likely_wrong",
  "expected_label": "Unknown",
  "reason": "The Bank component follows the artificial domain frame, not a natural relief shoulder.",
  "suspected_cause": "domain_frame_artifact",
  "needs_viewer": false
}
```

После этого deterministic `review_gate` решает, в какой viewer layer попадёт сущность.

AI не является enforcement engine.  
AI является reviewer/rule proposer.  
Enforcement делает обычный deterministic код.

## Архитектура

Добавить:

```text
src/validate/geometry_export.{h,cpp}
src/validate/geometry_probe.{h,cpp}
src/validate/geometry_observation.{h,cpp}
src/validate/review_case.{h,cpp}
src/validate/review_gate.{h,cpp}

tools/geometry_review.cpp
tools/review_gate.cpp
```

## 1. Raw geometry export

Код должен уметь экспортировать геометрию и labels до/после операции:

```text
build/audit/<run_id>/geometry/before_vertices.csv
build/audit/<run_id>/geometry/before_edges.csv
build/audit/<run_id>/geometry/before_faces.csv

build/audit/<run_id>/geometry/after_vertices.csv
build/audit/<run_id>/geometry/after_edges.csv
build/audit/<run_id>/geometry/after_faces.csv

build/audit/<run_id>/geometry/labels.csv
build/audit/<run_id>/geometry/operation_log.json
build/audit/<run_id>/geometry/geometry_diff.json
```

Raw export нужен для воспроизводимости и debug.  
Агент не должен читать только raw coordinates как основной review format.

Минимальные записи:

```cpp
struct VertexRecord {
    int id;
    double x, y, z;
    SourceKind sourceKind; // Original, Inserted, Derived
    std::string sourceFeatureId;
};

struct EdgeRecord {
    int id;
    int v0;
    int v1;
    SourceKind sourceKind;
    bool isSourceContourEdge;
    bool isBoundaryEdge;
};

struct FaceRecord {
    int id;
    int v0, v1, v2;
    Point3 centroid;
    Vec3 normal;
    double slopeDeg;
    double aspectDeg;
    BathyFeature label;
};

struct GeometryLabelRecord {
    EntityRef entity;
    BathyFeature label;
    double confidence;
    std::string hypothesis;
};

struct OperationLogRecord {
    std::string operationType; // insert_vertex / classify_face / smooth_normal / rebuild_fan
    EntityRef sourceEntity;
    std::vector<EntityRef> createdEntities;
    std::vector<EntityRef> changedEntities;
    std::string hypothesis;
    std::string reason;
};
```

## 2. Geometry observation packets

`geometry_probe` строит локальное описание вокруг изменённой или классифицированной сущности.

Минимальный API:

```cpp
struct GeometryProbeRequest {
    EntityRef entity;
    BathyFeature predictedLabel;
    std::string hypothesis;
    int kRing = 2;
};

struct GeometryObservationPacket {
    std::string caseId;
    EntityRef entity;
    BathyFeature predictedLabel;
    std::string hypothesis;

    LocalContext local;
    BeforeAfterDelta delta;
    CrossSectionSet crossSections;
    ShapeDescriptors shape;
    SourceDistances distances;
    ComponentStats component;
    ClassificationEvidence evidence;
    std::vector<std::string> reviewerQuestions;
};
```

### 2.1 Local context

Для каждой review-сущности:

- entity type/id;
- centroid x/y/z;
- k-ring neighbourhood size;
- connected component id/size for same label;
- whether component touches scene boundary;
- whether component is aligned with rectangular domain frame;
- whether entity was original or created by algorithm;
- whether label existed before or appeared after operation;
- nearby source contour/sounding/wall/pier/domain objects.

### 2.2 Before/after delta

- created vertices count;
- deleted entities count;
- changed faces count;
- max z delta in neighbourhood;
- max normal angle delta;
- max slope delta;
- whether new local minimum appeared;
- whether new local maximum appeared;
- whether spike/wrinkle candidate appeared;
- changed labels inside/outside expected neighbourhood.

Это наблюдения, не verdict.

### 2.3 Cross-sections

Для каждой review-сущности построить 2–4 локальных профиля:

- across nearest contour;
- along nearest contour;
- across local gradient;
- along candidate channel axis, если известен.

Для каждого профиля:

```text
sample_index
x
y
z_before
z_after
distance_from_center
slope
curvature_approx
label
```

Плюс summary:

```text
profile_shape: trough / ridge / monotonic_slope / isolated_spike / flat / unclear
center_role: local_minimum / local_maximum / side_slope / shoulder / boundary_edge / unclear
continuity: coherent / fragmented / one_face_wide / unclear
```

### 2.4 Shape descriptors

- slope magnitude;
- aspect;
- curvature sign/strength, если есть;
- normal consistency along contour;
- normal jump before/after;
- component elongation;
- component width/length;
- alignment with source contour;
- alignment with domain frame;
- isolation score;
- spike score;
- wrinkle score.

### 2.5 Source distances / semantic anchors

- distance to scene/domain boundary;
- distance to chart wall;
- distance to pier/dry area;
- distance to source contour;
- distance to source sounding;
- distance to candidate channel axis;
- distance to held-out contour/sample, если есть.

### 2.6 Classification evidence

Для классифицированной сущности:

- predicted label;
- classifier confidence/score;
- competing class scores, если есть;
- key feature values used by classifier;
- final decision reason, если алгоритм его экспортирует;
- whether label belongs to small isolated component;
- whether same label existed before operation.

## 3. Selection of review cases

`geometry_review` не должен генерировать карточку для каждой грани. Он должен выбрать top-N suspicious/important cases.

Первый набор эвристик отбора:

- all new labels;
- changed labels;
- small connected components;
- labels near domain frame;
- `Channel` where `center_role != local_minimum`;
- `Bank` near artificial boundary;
- features that appeared after inserted vertex;
- large normal jump;
- large local z spike;
- faces on/near wall/pier/dry/domain zones;
- worst cases by suspicion score.

Параметры:

```text
--max-cases 50
--hypothesis current_089
--run-id <id>
```

## 3.1 Probe self-calibration (проверка дескрипторов ДО агента)

Самый частый провал проекта (JOURNEY: «метрика решает», дважды неверная метрика → неверный
вывод; finite-diff на отступе ловил кривизну как излом). Поэтому probe сначала проверяется на сценах
с **аналитически известной истиной**, и только пройдя проверку — кормит агента. Расхождение дескриптора
с истиной = hard fail probe, ДО self-review. Это закрывает риск №1 «метрика наблюдений врёт».

### Калибровочный corpus (аналитика, ground truth известен)

Сцена `CALIB_CHANNEL` — синтетический канал, ось `x = 520 + 120·sin(0.0055·y)` (та же истина, что в
`channel_probe`).

| entity     | условие выбора            | обязательные значения дескрипторов |
|------------|---------------------------|------------------------------------|
| axis face  | centroid на оси (dist_to_axis ≤ tol) | center_role=local_minimum; is_local_minimum=true; profile_shape(across)=trough; distance_to_channel_axis ≤ tol |
| wall face  | ~7 м от оси               | center_role=side_slope; is_local_minimum=false; profile_shape=monotonic_slope; slope_magnitude=high; distance_to_channel_axis ≈ 7 ± tol |

Сцена `CALIB_WALL098` — причальная стенка x≈770, `buildWall` шаг 20 м, коллинеарный веер
(полоса |x−770|<30, ~16–19 коллинеарных узлов, ~117 граней — замер 098).

| entity   | условие             | обязательные значения |
|----------|---------------------|-----------------------|
| fan face | в полосе |x−770|<30 | distance_to_chart_wall ≤ tol; fan_triangulation_artifact=true; continuity ∈ {one_face_wide, fragmented}; component почти коллинеарный/вертикальный; selection ОБЯЗАН выбрать (faces near wall/pier) |

Сцена `CALIB_BANK_FRAME` — синтетический `Bank` на прямоугольной рамке.

| entity     | условие     | обязательные значения |
|------------|-------------|-----------------------|
| frame face | на рамке    | distance_to_domain_frame ≤ 1.0; component_touches_boundary=true; component_alignment=rectangular_frame; source_feature_nearby=none; appeared_after=vertex_insertion; profile_shape ∈ {one_sided_edge_artifact, isolated_spike} |

Сцена `CALIB_RIDGE_IN_CHANNEL` (§50) — грань на дне канала не должна нести ridge/Bank.

| entity     | условие         | обязательные значения |
|------------|-----------------|-----------------------|
| floor face | на дне канала   | center_role=local_minimum; profile_shape=trough; ridge/Bank-признаки отсутствуют |

Эти таблицы = ассерты `leadline_tests`. Probe-выход ≠ ожидание (за пределами tol) → probe сломан,
прогон падает ДО агента.

### Дубль критичного дескриптора + расхождение → unclear

`center_role` считать ДВУМЯ независимыми путями:

- от локального z-экстремума в k-ring;
- от расстояния/знака к оценённой оси канала.

Совпали → токен. Разошлись → `center_role = unclear` (+ оба сырых значения в карточке). `unclear`
никогда не идёт в approved. Так «уверенно неверная метрика» превращается в честное `unclear`, а не в
ложный approved. Это правило «развилка → спайк, не слепой фикс» (JOURNEY).

### Audit-first: сырьё перед summary

Каждый summary-токен (`profile_shape`, `center_role`, `spike_score`) в карточке обязан печататься
РЯДОМ с сырыми числами, из которых выведен (профиль z, расстояния, углы). Иначе мис-суммаризация
профиля незаметна. Правило из JOURNEY 098: «послойная абстракция → фигня → audit-first на реальных
числах».

### Реальный чарт обязателен (фикстур мало)

JOURNEY: «скептик-гейт на фикстуре НЕ ловит пробелы»; «на реальном входе ловит классы дефектов,
недоступные фикстуре». Поэтому приёмка `#100` требует ≥1 прогон на **реальном чарте** (US5CA13M), не
только handcrafted-сцены. Handcrafted допустимы как unit, но не как доказательство. Это закрывает
риск №2 «фикстуры зелёные, реальные данные гнилые».

### Замороженный regression corpus из вскрытых тупиков

Зафиксировать как regression-набор уже диагностированные дефекты с known-correct исходом:

- 098 стеночный веер → карточка обязана зажечь `fan_triangulation_artifact`, gate → likely_wrong/suspicious;
- §50 гребень-в-русле → ridge/Bank на дне канала, gate → likely_wrong;
- `channel_probe` side-slope `Channel` → gate → likely_wrong (`Slope` ожидаемо).

Это «стартовый corpus ошибок» из самой задачи, но с зафиксированным ожиданием: система обязана ловить
уже известное плохое.

## 4. Review case cards

На основе `GeometryObservationPacket` генерировать:

```text
build/audit/<run_id>/review_cases/case_0001.md
build/audit/<run_id>/review_cases/case_0002.md
...
build/audit/<run_id>/review_cases.jsonl
build/audit/<run_id>/geometry_review_prompt.md
```

`review_cases.jsonl` должен иметь стабильные:

```text
case_id
entity
bbox
predicted_label
hypothesis
suspicion_reasons
```

### Пример: `Bank` на границе сцены

```md
# Review case 0001

## Claimed result

Entity: face 18291  
Predicted label: `Bank`  
Hypothesis: `current_089`

## Local context

The face is 0.15 m from the scene boundary.
The connected `Bank` component touches the domain frame.
The component is aligned with the rectangular scene border.
The component contains 4 faces.
No source bank/shore/wall object is near the component.

## Before/after

The label appeared after vertex insertion.
No original source vertices moved.
Max normal angle jump in the 2-ring neighbourhood: 41 degrees.
A new local maximum appeared near the inserted vertex.

## Cross-section normal to nearest contour

z profile after operation:

```text
-9.8, -9.6, -8.2, -9.5, -9.8
```

Profile summary:

- shape: isolated_spike
- center role: local_maximum
- continuity: one_face_wide
- boundary alignment: high

## Question

Is `Bank` plausible here, or is this more likely a domain-frame / insertion artifact?
```

### Пример: `Channel` на стенке канала

```md
# Review case 0002

## Claimed result

Entity: face 22017  
Predicted label: `Channel`  
Hypothesis: `current_089`

## Local context

The face lies inside a broad channel-like corridor.
Nearest estimated channel axis is 7.4 m away.
The face is on the descending side wall, not on the local bottom.
Connected `Channel` component covers both bottom and side wall.

## Cross-section across the local form

```text
left plateau:   -8.0
left wall:     -10.2
current face:  -12.8
channel axis:  -15.1
right wall:    -10.4
right plateau: -8.2
```

Profile summary:

- shape: monotonic_slope at current face
- center role: side_slope
- local minimum: no
- slope magnitude: high
- trough axis nearby but not at current face

## Question

Should this face be `Channel`, or is `Slope` more plausible?
```

## 5. Class definitions for self-review

`geometry_review_prompt.md` должен включать словарь классов. Без этого агент будет путать `Channel` как весь канал и `Channel` как дно/ось.

Минимальный словарь:

```text
Bank:
  coherent relief shoulder / raised transition;
  must not be an artificial scene boundary;
  must not be an isolated insertion spike;
  must not be a rectangular domain-frame artifact.

Channel:
  elongated concave trough, bottom, or axis-like region;
  not the whole visual corridor;
  not the monotonic side wall of a channel;
  not a wall/pier/domain-frame artifact.

Slope:
  monotonic inclined surface;
  includes side wall of a channel when the face is not the local trough bottom/axis.

Wall:
  chart-supported near-vertical or curtain-like boundary;
  not a random horizontal TIN face unless explicitly modeled as such.

Unknown:
  use when local evidence is insufficient or feature belongs to artificial boundary/noise.
```

## 6. Agent self-review

Агент обязан прочитать `review_cases/*.md` или `geometry_review_prompt.md` и создать:

```text
build/audit/<run_id>/self_review.jsonl
```

Формат одной строки:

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

## 7. Review gate

Добавить:

```text
src/validate/review_gate.{h,cpp}
tools/review_gate.cpp
```

`review_gate` читает:

```text
build/audit/<run_id>/review_cases.jsonl
build/audit/<run_id>/self_review.jsonl
build/audit/<run_id>/geometry/labels.csv
build/audit/<run_id>/geometry/geometry_diff.json
optional build/audit/<run_id>/deterministic_contract_report.json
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

## 7.1 Hardening gate: агент только понижает

Организующий принцип (из JOURNEY: «скептик-гейты спасают», все развороты дал не self-check агента, а
человек/гейт): в `approved` пускает **детерминированный контракт**, а не слово агента. Вердикт агента
может только ПОНИЗИТЬ, никогда не поднять сам по себе. Это закрывает риск №3 «self-review — выдача
желаемого».

`approved` требует ВСЕ условия:

- `verdict == plausible`;
- present non-empty `falsified_if` (см. ниже);
- НЕ упал ни один deterministic contract;
- probe НЕ пометил `center_role`/`profile_shape` как `unclear`.

Любое нарушение → не approved.

### plausible требует фальсификатор

Расширить self_review-схему обязательным (для `plausible`) полем:

```json
"falsified_if": "center_role becomes side_slope or is_local_minimum=false"
```

`plausible` без непустого `falsified_if` → авто-понижение в `suspicious`. Это «подозревай свою
реализацию раньше, чем объявлять тупиком» (JOURNEY §47) как обязательное поле — ленивое «выглядит ок»
поставить трудно.

### Адверсариальный проход по plausible

По кейсам, помеченным `plausible`, агент делает ОДИН проход с рамкой: «найди сильнейшую причину, почему
метка НЕВЕРНА». Нашёл реальную геом. контру → понизить. Один проход (YAGNI). Это скептик-проход
(JOURNEY §47.2, §72), направленный на собственный вердикт.

### Deterministic override = существующие скептик-гейты

`deterministic_contract_report.json` производится прогоном УЖЕ существующих скептик-гейтов по run-у
(linear precision, interpolation, аналитический C1, overshoot, containment-guard, prominence+знак κc).
Это мост к тому, что в проекте реально держит линию.

Seed-контракты (из вскрытых тупиков, см. §3.1 regression corpus):

- `no_bank_on_domain_frame`: Bank near frame + no source feature → fail;
- `channel_only_at_minimum`: Channel где `is_local_minimum=false` → fail;
- `no_fan_on_wall`: `fan_triangulation_artifact` в полосе стены → fail;
- `no_ridge_in_channel_floor` (§50): ridge/Bank на `center_role=local_minimum` → fail.

Failed contract для entity → override любого `plausible` → likely_wrong/quarantine.

### approved ≠ shippable

`approved` = «прошёл триаж + детерминированные контракты», НЕ «можно без человека». Viewer метит слой
`approved (pending visual gate)`, пока существующий `gates/*.png` по этому run-у не подписан.
Человеческий визуальный гейт остаётся финалом (JOURNEY: правду давала картинка). Это закрывает риск №4
«automation theater».

### gate_calibration.json — ошибка самого гейта

Когда человек ПОЗЖЕ отклоняет approved-фичу (или одобряет quarantine) — лог как `gate_miss` /
`gate_false_negative` в `build/audit/<run_id>/gate_calibration.json`. Растут промахи → гейт даёт ложную
уверенность, и это видно. «Гейт меряет худшее место» (JOURNEY), применённое к мета-гейту.

### Run-level method-smell (диагностика, не порог)

В `review_gate_report.txt` печатать популяционные доли за run:

- `% Channel faces с center_role != local_minimum`;
- `% Bank components, касающихся рамки`;
- `% faces с fan_triangulation_artifact у стены`.

Это WARNING уровня прогона, НЕ авто-fail и НЕ tuned threshold (см. Non-goals). Изолированный кейс —
лейбловая ошибка (дело gate); систематическая доля — методный красный флаг, который per-case гейт не
видит (JOURNEY §48: «не один класс, а три — ПОМЕРИЛ популяцию»). Заодно ловит нормализацию девиации:
консистентный по сцене мислейбл, который агент по-кейсово благословил бы как plausible (риск №5).

## 8. Viewer integration

Viewer не должен напрямую читать сырой classifier output как основной слой.

После этой задачи viewer должен читать только gate output:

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

Raw classifier labels можно открыть только как debug layer, не как основной результат.

## 9. Optional numeric feature audit layer

Старый `Unified feature audit harness` оставить как optional lower layer.

Он полезен там, где есть truth/weak labels:

- synthetic exact truth;
- real-chart weak labels;
- forbidden zones;
- held-out samples;
- manually approved golden samples.

В этом режиме можно считать:

- confusion matrix;
- TP/FP/FN;
- precision/recall/F1;
- coverage;
- worst false positives;
- missed positives;
- per-class regression budget.

Но numeric audit не заменяет geometry review gate.

Правильное место:

```text
numeric feature audit:
  считает измеримые метрики, где есть labels/truth;

geometry review:
  создаёт карточки для смысловой проверки;

self-review gate:
  не даёт сырым labels попасть во viewer без самопроверки.
```

## 10. CLI

### geometry_review

```text
./build/geometry_review --run-id <run_id> --hypothesis current_089 --max-cases 50
```

Создаёт:

```text
build/audit/<run_id>/geometry/*
build/audit/<run_id>/review_cases/*
build/audit/<run_id>/review_cases.jsonl
build/audit/<run_id>/geometry_review_prompt.md
```

### review_gate

```text
./build/review_gate --run-id <run_id> --strict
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

## 11. Tests

Добавить:

```text
tests/geometry_review_test.cpp
tests/review_gate_test.cpp
```

### geometry_review tests

Покрыть:

- построение k-ring neighbourhood;
- connected component by label;
- deterministic ordering of review cases;
- profile summary generation;
- before/after delta extraction;
- stable `case_id`;
- selection of suspicious cases;
- **probe self-calibration на аналитике** (§3.1): `CALIB_CHANNEL` (axis→local_minimum, wall→side_slope),
  `CALIB_WALL098` (fan→fan_triangulation_artifact), `CALIB_BANK_FRAME`, `CALIB_RIDGE_IN_CHANNEL` —
  дескриптор ≠ ground truth → fail;
- **дубль center_role**: расхождение двух путей → `center_role=unclear`;
- **audit-first**: summary-токен печатается рядом с сырыми числами.

### review_gate tests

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
- **plausible без `falsified_if` → suspicious** (downgrade);
- **probe `center_role=unclear` → needs_viewer** даже при plausible;
- **seed-контракты** (no_bank_on_domain_frame / channel_only_at_minimum / no_fan_on_wall /
  no_ridge_in_channel_floor) override plausible на regression corpus;
- **gate_calibration.json** пишется при human-override;
- **method-smell** доли печатаются в `review_gate_report.txt`.

## Что сделать

1. Добавить raw geometry export:
   - vertices/faces/edges before;
   - vertices/faces/edges after;
   - labels;
   - operation log;
   - geometry diff.

2. Реализовать `src/validate/geometry_probe.{h,cpp}`:
   - k-ring neighbourhood;
   - connected component by label;
   - source/object distances;
   - before/after delta;
   - local profile sampling.

3. Реализовать `src/validate/geometry_observation.{h,cpp}`:
   - `GeometryObservationPacket`;
   - `LocalContext`;
   - `BeforeAfterDelta`;
   - `CrossSectionSet`;
   - `ShapeDescriptors`;
   - `ClassificationEvidence`.

4. Реализовать `src/validate/review_case.{h,cpp}`:
   - markdown case cards;
   - JSONL case records;
   - deterministic ordering by suspicion score, then entity id.

5. Добавить `tools/geometry_review.cpp`.

6. Добавить schema/parser для `self_review.jsonl`.

7. Реализовать `src/validate/review_gate.{h,cpp}`.

8. Добавить `tools/review_gate.cpp`.

9. Реализовать export viewer layers:
   - approved;
   - suspicious;
   - likely_wrong;
   - needs_viewer;
   - quarantine.

10. Обновить viewer/probe integration:
    - viewer читает gate output;
    - raw labels доступны только как debug layer.

11. Добавить agent workflow rule в `AGENTS.md` или аналог:
    - geomorph result is not viewer-ready until geometry_review produced cases, agent wrote self_review, and review_gate produced approved/audit layers.

12. Добавить минимум два handcrafted/real-chart сценария:
    - `Bank` near domain frame;
    - `Channel` on channel side wall where `Slope` is more plausible.

13. Подключить `current_089` как первую hypothesis.

14. Сохранить первые review cases and self-review в `WIP/JOURNEY`:
    - не как доказательство успеха;
    - как стартовый corpus ошибок, которые агент должен научиться читать.

## Acceptance / DoD

- `./build/geometry_review --run-id <run_id>` создаёт:
  - raw geometry artifacts;
  - `geometry_diff.json`;
  - `review_cases/*.md`;
  - `review_cases.jsonl`;
  - `geometry_review_prompt.md`.

- Review card для каждой выбранной сущности содержит:
  - entity id;
  - predicted label;
  - local context;
  - before/after delta;
  - cross-section summaries;
  - source distances;
  - component stats;
  - classification evidence;
  - question for reviewer.

- Есть минимум две проверочные карточки:
  - `Bank` на границе сцены;
  - `Channel` на стенке канала, где более вероятен `Slope`.

- Агент создаёт валидный `self_review.jsonl`.

- `./build/review_gate --run-id <run_id> --strict` создаёт:
  - `review_gate_report.txt`;
  - `review_gate.json`;
  - `approved_features.json`;
  - `audit_suspicious_features.json`;
  - `audit_likely_wrong_features.json`;
  - `audit_needs_viewer_features.json`;
  - `audit_quarantine_features.json`.

- Если `self_review.jsonl` отсутствует:
  - approved output пустой;
  - reviewed cases уходят в quarantine;
  - gate report объясняет причину.

- `likely_wrong`, `suspicious`, `unclear`, `needs_human_viewer` не попадают в approved.

- Viewer показывает approved/audit layers из gate output, а не сырой classifier output.

- `leadline_tests` покрывает:
  - geometry review packet generation;
  - gate routing;
  - deterministic ordering;
  - missing/invalid self-review cases.

- Для 089 запрещено объявлять feature/classifier viewer-ready без:
  - generated review cases;
  - valid self-review;
  - review gate output.

- **Probe self-calibration (§3.1) проходит** на всех `CALIB_*` сценах; расхождение = hard fail до агента.

- **Прогнан ≥1 реальный чарт** (US5CA13M), не только handcrafted-сцены.

- **Regression corpus** (098 fan, §50 ridge-in-channel, channel_probe side-slope) даёт ожидаемые
  likely_wrong/suspicious, никогда approved.

- **approved требует ВСЕ**: plausible + non-empty `falsified_if` + no failed contract + probe не unclear.
  `approved`-слой во viewer помечен `pending visual gate`, пока `gates/*.png` не подписан.

- `deterministic_contract_report.json` собран прогоном существующих скептик-гейтов; seed-контракты
  активны.

- `gate_calibration.json` пишется при human-override; `review_gate_report.txt` печатает method-smell доли.

## Non-goals

- Не писать agent-written local geometry laws в этой задаче.
- Не утверждать, что agent self-review является истиной.
- Не заменять human viewer полностью.
- Не делать automatic human approval.
- Не делать полноценный ML classifier.
- Не делать image/multimodal review обязательным.
- Не тюнить финальные пороги 089 в этой задаче.
- Не тащить validate/probe/gate код в production geomorph path.
- Не пытаться заставить агента читать всю TIN-сцену как raw coordinates.
- Не делать method-smell авто-fail или tuned-threshold — только диагностический WARNING (v1).
- Не делать больше одного адверсариального прохода по plausible (v1).
- Не вводить budgets/allowlist для suspicious в первой версии — дефолт консервативный.

## После этой задачи

Следующая задача должна быть отдельной:

```text
#101 — Agent-written local geometry laws
```

Смысл:

1. брать `likely_wrong` и `suspicious` cases;
2. агент предлагает local deterministic laws;
3. человек/critic переводит law из `proposed` в `approved`;
4. deterministic runner исполняет approved laws после каждой итерации;
5. повторные ошибки ловятся уже без self-review.

Примеры будущих laws:

```yaml
id: no_bank_on_domain_frame_case_0001
scope:
  chart: real_chart_095
  bbox: [...]
preconditions:
  distance_to_domain_frame_m: "<= 1.0"
  source_feature_nearby: false
assert:
  predicted_label: not Bank
rationale:
  Domain frame is artificial and must not be classified as seabed Bank.
status: proposed
```

```yaml
id: channel_side_wall_not_channel_case_0002
scope:
  chart: real_chart_095
  bbox: [...]
preconditions:
  center_role: side_slope
  cross_section_shape: monotonic_slope
  is_local_minimum: false
assert:
  predicted_label: not Channel
preferred:
  predicted_label: [Slope, Unknown]
rationale:
  Channel means trough bottom or axis, not monotonic side wall.
status: proposed
```
