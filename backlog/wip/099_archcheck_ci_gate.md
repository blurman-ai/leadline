# 099 — Archcheck gate in CI

- Стадия: 0 foundation
- Модуль: GATES
- Сложность: quick_win
- Зависит от: —
- Блокирует: —
- Дата старта: 2026-06-24

## Цель
Встроить `archcheck` из `/home/localadm/projects/cpparch/docs/ci_usage.md` в CI
`leadline`, чтобы GitHub Actions проверял архитектурные include-регрессии.

## Что сделать
- Добавить отдельный CI job для `archcheck`, не смешивая его с текущими build/test,
  static-analysis и coverage job.
- На `push` в `master` запускать полный scan дерева исходников проекта.
- На `pull_request` в `master` запускать `archcheck --diff` против
  `origin/${{ github.base_ref }}..HEAD`.
- Для PR сохранять отчёт в Step Summary и валить job только при gated-регрессии.
- Не трогать текущие незакоммиченные изменения, не связанные с CI.

## Acceptance (DoD)
- `.github/workflows/ci.yml` содержит archcheck job с `fetch-depth: 0` для корректного
  PR diff.
- `archcheck` собирается в CI из репозитория `blurman-ai/cpparch`.
- Full scan не захватывает checkout/build самого `cpparch`.
- YAML синтаксически валиден.

## Результат
- Добавлен отдельный job `archcheck` в `.github/workflows/ci.yml`.
- На `push` запускается full scan: `/tmp/cpparch/build/src/archcheck .`.
- На `pull_request` запускается diff gate:
  `/tmp/cpparch/build/src/archcheck --diff "origin/${{ github.base_ref }}..HEAD" .`.
- PR-отчёт пишется в `$GITHUB_STEP_SUMMARY` и sticky-comment, затем job падает
  только если `archcheck` вернул gated-регрессию.
- Локально проверено: YAML парсится, full scan чистый, diff scan против
  `origin/master..HEAD` корректно отработал.

## Источник
- `/home/localadm/projects/cpparch/docs/ci_usage.md`
