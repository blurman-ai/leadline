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
- `.github/workflows/ci.yml` содержит archcheck job; PR diff резолвит base через
  shallow depth=1 дофетч (см. «Оптимизация» ниже), без `fetch-depth: 0`.
- `archcheck` ставится в CI из release `blurman-ai/cpparch` (pinned + checksum).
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

## Оптимизация: убран `fetch-depth: 0` (2026-06-25)

Первый реальный прогон показал: job `Archcheck` ~13 c, и львиная доля — это
`actions/checkout` с `fetch-depth: 0` (вся история git) + провижининг, а НЕ скан
(<1 c). На больших репах полная история = десятки секунд/сотни МБ впустую → плохое
первое впечатление.

Находка (разобрано в cpparch #143): `archcheck --diff` нужен **только срез
base-дерева**, не история — он делает `git diff` (tree-vs-tree) и `git worktree add`
(checkout одного дерева), без `rev-list`/`merge-base`.

Сделано в `ci.yml`:
- `checkout` без `fetch-depth: 0` (shallow depth=1);
- новый шаг (только на `pull_request`): `git fetch --no-tags --depth=1 origin
  "+refs/heads/$base:refs/remotes/origin/$base"` — один снапшот base;
- diff остался `origin/${{ github.base_ref }}..HEAD`;
- full scan (push) истории не требует вообще.

Проверено локально на shallow-клоне самого leadline: в графе 2 коммита (не история),
`origin/_base` резолвится, `archcheck --diff origin/_base..HEAD .` → `baseline_nodes:
150`, `gate: ok`, exit 0, advisory-находки на месте. YAML валиден.

⚠️ Важно: base обязан дофетчиться — иначе archcheck не падает, а сравнивает с пустым
деревом (ложный gate). Ужесточение на стороне инструмента — cpparch #144.

## Источник
- `/home/localadm/projects/cpparch/docs/ci_usage.md`, `docs/ci_integration.md`
- cpparch #143 (shallow base-fetch), #144 (unresolved-baseline → exit 2)
