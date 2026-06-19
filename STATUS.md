# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-19._

## Фаза

**Foundation готов → Стадия 1 (data).** Фундамент собран и зелёный; данных пайплайна ещё нет.

## Текущие цели

**M1 — гейт Стадии 1 на аналитике** (первая видимая цель): разреженный чарт поверх
хиллшейда скрытой правды → `gates/stage1_sparse_over_truth.png`.
**M2 — тот же гейт на реальных публичных данных** (EMODnet DTM + NOAA ENC S-57) →
`gates/stage1_real_sparse_over_truth.png`.

Реальные данные — это вход + held-out truth для валидации, **не обучение** (leadline
детерминирован, ML тут нет). Аналитика идёт первой как офлайн-детерминированный CI-фикстур;
модули 006–009 source-agnostic, реальные данные проходят через те же модули.

Прогресс: **5 / 14** (фундамент готов; 014 линтеры/CI — вне исходной нумерации).

```
Фундамент (стадия 0) — ГОТОВ, все гейты зелёные:
[x] 001 doc skeletons          [x] 004 exact predicates (+exactness tests)
[x] 002 cmake + test harness   [x] 014 linters + checkers + CI
[x] 003 integer grid + geom

M1 (аналитика, офлайн):
[x] 005 analytic seabed        [ ] 008 DEPARE 10–20 + wall
[x] 006 coarse contours        [ ] 009 render hillshade+overlay
[ ] 007 sparse soundings       [ ] 010 stage-1 gate + invariant  ← M1

M2 (реальные публичные данные):
[ ] 011 EMODnet/GEBCO DTM ingest
[ ] 012 NOAA ENC (S-57) real chart features
[ ] 013 stage-1 gate on real data + invariant     ← M2
```

## Что уже есть

- Docs: `BRIEF.md`, `CLAUDE.md`, `GLOSSARY.md`, `DECISIONS.md`, `TIMELOG.md`, `THIRD_PARTY.md`,
  `docs/ROADMAP.md`, `docs/DATA_SOURCES.md`, `STATUS.md`.
- **Код (фундамент):** `src/point.h`, `src/grid.h` (`kGridMax=2^29`), `src/quantizer.{h,cpp}`,
  `src/predicates.{h,cpp}` (orient2d/inCircle в `__int128`), `src/main.cpp` (бинарь).
- **Тесты:** свой харнес (`tests/test_harness.h`) + 9 тестов (geometry, predicates exactness) — зелёные.
- **Качество/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`.
- Бэклог: 5 done в `completed/`, 9 в `new/` (005–013) + `backlog/README.md`.
- Скилы: `/backlog-review`, `/status-review`, `/commit`.
- GitHub: `blurman-ai/leadline` (private).

## Блокеры / ожидания

- Нет технических блокеров. Фундамент (001–004, 014) закрыт, гейты зелёные.
- Следующее — **M1**: задача `005` (аналитическое дно) → 006–010 до гейта Стадии 1.
- Открытый вопрос: лицензия (`LICENSE` ещё нет; BRIEF §5 хочет пермиссивную MIT/BSD).
- **Не закоммичено:** фундамент + линтеры/CI в worktree, ждут `/commit`.

## Следующий шаг

Взять `001` (или `002`) в `backlog/wip/` и начать. До первого кода пайплайна —
подтвердить план Стадии 1 с автором.
