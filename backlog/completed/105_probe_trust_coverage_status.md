# 105 — PROBE TRUST: rollup-статус достоверности окна пробы (#103 R1)

- Стадия: 4 / validate (probe)
- Модуль: VALIDATE / PROBE
- Сложность: small
- Статус: **completed** (2026-06-25)
- Открыто: 2026-06-25 · Завершено: 2026-06-25
- Отколото от: 104 (спайк диагностики; спека R1 там)
- Related: 103 (раз-проба `inspect_at`), 100 (inspection package — кандидат на бэкпорт)
- Коммиты: producer + dedup `ad500a9`; consumer-wiring (печать + meta + buildMeshFromChart→stage4) `5b95631`/`3aa5e67`

## Цель

Свести уже собираемые пробой счётчики в **один честный статус «можно ли доверять этому окну»**
(`coverage = full | partial | weak`) + строку `interpretation_status=agent_required`, чтобы дешёвый
агент не заявлял форму на неадекватном окне (off-mesh / всё-sliver), не пересобирая доверие из
разбросанных чисел. Статус про **адекватность ИЗМЕРЕНИЯ**, не про форму — форму по-прежнему судит агент.

## Как работает

- Чистая функция `probeTrust(gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull)` в
  `src/validate/section_probe.{h,cpp}` — детерминирована, только из целых счётчиков. Возвращает
  `ProbeTrust` (счётчики + `ProbeCoverage`).
- `tools/inspect_at.cpp` (consumer): в `writeArtifacts` после `writeSections` считает `gridValid`
  (число on-mesh узлов 10×10), `totalEdges`, `measuredEdges = totalEdges − n_sliver`, флаг
  `geoSectionsFull` (легли ли geo-изобаты), зовёт `probeTrust`, печатает строку `trust:` рядом с сырьём
  и пишет 7 полей в `meta.txt`.
- Правило (rollup по всем слоям окна):
  - `weak`  — `on-mesh < 60%` **или** все рёбра sliver (`measuredEdges == 0`): мерить нечем, форму не заявлять;
  - `full`  — `on-mesh ≥ 95%` **и** geo-сечения легли **и** `measuredEdges/totalEdges ≥ 50%`;
  - `partial` — иначе (числам можно верить с оговоркой).

## Чем управляется

Три `constexpr`-порога в `probeTrust` (в `section_probe.cpp`), все — про **измеримость окна, не про форму**:

| Порог | Значение | Смысл |
|---|---|---|
| `kOnMeshWeak`  | 0.60 | ниже доли on-mesh узлов окну верить нельзя |
| `kOnMeshFull`  | 0.95 | выше — покрытие сетки полное |
| `kMeasuredFull`| 0.50 | доля измеримых (не-sliver) рёбер для `full` |

Сигнатура `probeTrust` (5 аргументов) **залочена** call-site'ом `inspect_at.cpp` — менять её нельзя,
не правя consumer.

## Гейт (синтетическое дно, проверено глазами 2026-06-25)

Все три статуса достижимы и согласованы с сырьём, детерминированно:

| точка | on-mesh | measured edges | geo | статус |
|---|---|---|---|---|
| (770,360) стена | 100/100 | 24/30 (80%) | full | **full** |
| (566,500) канал | 100/100 | 18/51 (35%) | full | **partial** |
| (8,500) у края | 90/100 | **0/47 (всё sliver)** | skipped | **weak** |
| (6,6)/(995,995) угол | 49/100 | 1/1 | skipped | **weak** |

`weak` на (8,500) — ровно целевой кейс BANK-1: гладкость неизмерима, окно честно помечено «форму не заявлять».

## Тест-инвариант

`tests/section_probe_test.cpp` → `LL_TEST(probe_trust)`: 5 проверок чистой функции (Full / Weak<60% /
Weak all-sliver / Partial / Partial-no-geo-sections). Прогон: `./build/debug/leadline_tests` → `probe_trust [OK]`,
весь набор 288/0. Format/cppcheck/lizard зелёные (`args≤5` проходит).

## Как диагностировать

```
./build/debug/inspect_at --at-world <x> <y> --run-id <id>     # строка trust: рядом с сеткой+рёбрами
cat build/audit/<id>/probe/x<x>_y<y>/meta.txt                 # поля coverage_status/onmesh_nodes/...
```
Строка `trust:` должна согласовываться с `region:`/`edges in patch:` того же прогона. Если противоречит
(напр. `full` при доминирующих sliver) — баг порога/счёта, чинить до вывода.

## Изменённые файлы

- `src/validate/section_probe.{h,cpp}` — `ProbeCoverage`, `ProbeTrust`, `probeTrust` (producer).
- `tools/inspect_at.cpp` — consumer (вызов + печать + meta); подключён в `5b95631`/`3aa5e67`.
- `tools/headline_real.cpp` — снят дубль `buildMeshFromChart` (теперь в `stage4`); вместе с producer
  это расшило сборку HEAD (вызов был, определения не было).
- `tests/section_probe_test.cpp` — кейс `probe_trust`.

## Known limitation / возможный follow-up (≤1)

`weak` ловится только в крайности (`measured==0` или `on-mesh<60%`). Почти-весь-sliver окно (напр.
(500,500): 2/40 измеримо) читается `partial` — защитимо (z-сетка и сечения там полные, слаб лишь слой
рёбер), но если нужно бить «почти-всё-sliver» жёстче — добавить floor на `measuredFrac` для `weak`.
Это **порог-твик (R1.1)**, заводить только по решению автора, не баг.

## Не делать

- Не классифицировать форму, не трогать `corridor.*`/`feature_label.*`/089.
- Не тащить needle/cap split и min-angle-распределение (это **R2** из #104 — отдельная задача, только если этого мало).
- Не вендорить Verdict/CGAL/Triangle.
