Create git commit with auto-detected changes following Conventional Commits 1.0.

Argument (optional): подсказка типа (например `/commit fix` или `/commit docs`).

Адаптировано из archcheck. Гейты условные: запускаются только если соответствующая
инфраструктура уже существует (на greenfield-этапе её ещё нет).

## Steps

1. `git status` — изменённые/неотслеживаемые файлы.
2. `git diff` — содержимое изменений.
3. **Auto-format (если есть `.clang-format`)** — переформатировать изменённые/новые `.h`/`.cpp`:
   ```bash
   { git diff --name-only HEAD; git ls-files --others --exclude-standard; } \
     | grep -E '\.(h|cpp)$' | xargs -r clang-format -i
   ```
4. **Build + test gate (если есть `CMakeLists.txt`)** — реальная сборка Debug и тесты:
   ```bash
   cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
   cmake --build build/debug
   ( cd build/debug && ctest --output-on-failure )
   ```
   Любой шаг упал — **остановиться**, вывести вывод, не продолжать до исправления.
5. **Gate-картинка.** Если коммит закрывает/продвигает стадию — убедиться, что её картинка
   лежит в `gates/`, и сослаться на неё в body. Нет картинки — стадия не закрыта (CLAUDE.md).
6. **Clean-room самопроверка.** Если коммит вводит нетривиальный метод — есть ли запись в
   `DECISIONS.md` с публичным источником? Нет источника — **остановиться** и спросить
   пользователя (CLAUDE.md §1), не коммитить.
7. Собрать сообщение по Conventional Commits:
   ```
   <type>(<scope>): <subject>

   [optional body]

   [optional trailers]
   ```
8. **Показать сообщение пользователю и ЖДАТЬ подтверждения.** Правки — переписать и показать снова.
9. Застейджить только релевантные файлы (никаких ключей/секретов; связанные `.h`+`.cpp` вместе;
   бинарники/картинки гейтов — только если относятся к коммиту).
10. Создать коммит через heredoc.
11. **Push — только если есть remote и пользователь не на default-ветке-без-апстрима.** Нет
    remote — пропустить, сказать пользователю. Force-push не использовать.
12. `git status` после — убедиться, что прошло.

## Type

| Type | Когда |
|---|---|
| `feat` | новая функциональность пайплайна |
| `fix` | багфикс |
| `docs` | только документация (BRIEF, DECISIONS, GLOSSARY, …) |
| `refactor` | изменение кода без изменения поведения |
| `test` | тесты или инвариантные проверки |
| `build` | build-система (CMake, зависимости) |
| `ci` | CI-конфиги |
| `perf` | оптимизация |
| `chore` | рутина: инфраструктура репо, скилы, конфиги, переименования |

## Scope

| Scope | Подсистема |
|---|---|
| `ingest` | загрузка DTM/чарта, sparse-source |
| `predicates` | точные целочисленные orient2d/incircle |
| `cdt` | триангуляция |
| `walls` | break-edges / стены |
| `dcel` | half-edge топология |
| `interpolate` | интерполяция на гранях |
| `contour` | контуринг / marching |
| `geomorph` | slope/flow/curvature/thalwegs над TIN |
| `routing` | routing-демо, passability, confidence |
| `validate` | сверка с ground truth, инварианты |
| `tools` | рендер/плоттинг (Python, только графики) |
| `gates` | картинки визуальных гейтов |
| `build` | CMake, упаковка |
| `docs` | BRIEF / GLOSSARY / DECISIONS / TIMELOG / THIRD_PARTY |
| `claude` | `.claude/` (settings, скилы) |
| `tasks` | `backlog/` |

Несколько scope — выбрать самый репрезентативный или опустить.

## Subject

≤ 72 символа, lowercase, без точки, императив (`add`, не `added`). Можно `(#NNN)`.

## Body

После пустой строки. Что и почему, не как. При закрытии стадии — ссылка на гейт-картинку.
При тестах — блок:
```
Tests-Run: test1, test2
Tests-Result: X/Y PASSED
```

## Trailers (AI-аудит)

```
AI-Assisted: Claude
Verified: <autotest / manual / build / gate-eyeballed / nothing>
Risk: low|med|high (причина)
Co-Authored-By: Claude <noreply@anthropic.com>
```

| Trailer | Когда обязателен |
|---|---|
| `AI-Assisted:` | любое участие ИИ |
| `Verified:` | всегда при `AI-Assisted` |
| `Risk:` | изменение предикатов, CDT, DCEL, геоморфологии; удаление кода |
| `Co-Authored-By:` | ИИ писал значительную часть |

**Risk:** `low` — доки/комментарии/мелочи; `med` — новый код, рефакторинг без смены семантики;
`high` — предикаты, геометрическое ядро (cdt/dcel), геоморфология, формат данных, инварианты.

## Разделять коммиты

- Код отдельно от тестов/фикстур.
- Геометрическое ядро отдельно от инфраструктуры.
- Рефакторинг отдельно от фич.
- Documentation-only — отдельный коммит.

## IMPORTANT

- Heredoc для сохранения форматирования.
- Match existing code style.
- Только реально изменённые файлы.
- Непонятно что включать — спросить.
- **Никогда не коммитить без явной команды** (`/commit` или «сделай коммит»).
