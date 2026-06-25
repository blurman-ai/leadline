# 105 — PROBE TRUST: rollup-статус достоверности окна пробы (#103 R1)

- Стадия: 4 / validate (probe)
- Модуль: VALIDATE / PROBE
- Сложность: small
- Статус: new
- Открыто: 2026-06-25
- Отколото от: 104 (спайк диагностики; полная спека R1 там)
- Related: 103 (раз-проба `inspect_at`), 100 (inspection package — возможный бэкпорт)

## Цель (в одну фразу)

Свести уже собираемые пробой счётчики в **один честный статус «можно ли доверять этому окну»**
(`coverage = full | partial | weak`) + строку `interpretation_status=agent_required`, чтобы дешёвый
агент не заявлял форму на неадекватном окне (off-mesh / всё-sliver), не пересобирая доверие из
разбросанных чисел.

## Рамка

- Статус про **адекватность ИЗМЕРЕНИЯ**, не про форму. Форму по-прежнему судит агент.
- Никаких порогов формы. Пороги — про измеримость (доля on-mesh, доля измеримых рёбер, легли ли geo-сечения).
- Clean-room-safe: только целые счётчики, детерминизм байт-в-байт.

## Что делать

Полная пошаговая спека (интерфейс `ProbeCoverage`/`ProbeTrust`/`probeTrust`, реализация с порогами,
точки подключения в `tools/inspect_at.cpp`, формат stdout + 7 полей `meta.txt`, тест-инвариант, гейт):

→ `backlog/new/104_agent_geometry_validation_diagnostics_spike.md`, секция **«R1 — спека для Хайку (PROBE TRUST block)»**.

Кратко:
- чистая `probeTrust(gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull)` в `src/validate/section_probe.{h,cpp}`;
- вызов + печать в `tools/inspect_at.cpp` (`writeArtifacts`, после строки `sections:` — там известен `geoSec`);
- 1 тест-кейс `probe_trust` в `tests/section_probe_test.cpp`.

## DoD

- [ ] `probeTrust(...)` чистая, в `section_probe.{h,cpp}`; тест `probe_trust` зелёный.
- [ ] `inspect_at` печатает `trust: coverage=…` и пишет `coverage_status`/`onmesh_nodes`/`total_nodes`/`measured_edges`/`total_edges`/`geo_sections_full`/`interpretation_status` в `meta.txt`.
- [ ] Прогон сверен глазами: `weak` на sliver-доминированном окне (BANK-1), `full`/`partial` на здоровом.
- [ ] Lint/format/lizard зелёные; коммит ≤50 строк; форму проба НЕ судит.

## Не делать

- Не классифицировать форму, не трогать `corridor.*`/`feature_label.*`/089.
- Не добавлять needle/cap split и min-angle-распределение (это R2 из #104 — отдельная задача, только если этого окажется мало).
- Не вендорить Verdict/CGAL/Triangle.

## Связь

- Источник решения: `104` (findings + полная спека R1).
- Возможный ≤1 follow-up: бэкпорт того же rollup в #100-пакет per-case — только если реальный кейс попросит.
