# 014 — Линтеры, чекеры и CI (по образцу archcheck)

- Стадия: 0 (foundation)
- Модуль: BUILD / CI
- Сложность: medium
- Зависит от: 002
- Блокирует: —

## Цель

Поставить те же проверки качества, что в archcheck: формат, статический анализ, пороги
сложности и CI на GitHub Actions — чтобы каждый коммит проходил единый гейт.

## Что сделать

- `.clang-format` (LLVM + Allman, 120 колонок, Regroup include).
- `.clang-tidy` (bugprone/performance/modernize/cppcoreguidelines/readability, шумные выкл.).
- `scripts/check.sh` — локальный гейт: format + cppcheck + lizard + build + ctest (clang-tidy warning-only).
- `.github/workflows/ci.yml` — три джобы: format-check; build-matrix (gcc-13, clang-18, clang-18-libc++); static-analysis (cppcheck + lizard gate, clang-tidy warning-only артефакт).

---

## Результат (выполнено 2026-06-19)
- **Реализовано:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- **Как работает:** `./scripts/check.sh` зеркалит CI; пороги lizard CCN≤15 / NLOC≤30 / args≤5 на `src/`; tests исключены из бюджета сложности.
- **Проверено локально:** все гейты зелёные — format OK, cppcheck OK, lizard OK, build OK, ctest 1/1, clang-tidy clean (после правки `modernize-use-auto` в quantizer).
- **Отличия от archcheck:** пути `src tests` (нет `include/`); нет FetchContent-кэша (свой тест-харнес); убрана dogfood-джоба (нет арх-чекера); бинарь `leadline`.
- **Диагностика:** CI собирает на gcc-13/clang-18 (портируемость), локально Astra g++ 8.3; расхождение версий clang-format может ругаться — в CI и локально пин 18.x.
- **Связь:** пороги — CLAUDE.md §Code quality; `/commit` вызывает те же проверки (условно, если есть `.clang-format`/`CMakeLists.txt`).
