# STATUS

Снимок «где мы сейчас». Регенерируется; источник истины по сделанному — `git` + `TIMELOG.md`,
по scope — [docs/ROADMAP.md](docs/ROADMAP.md). Обновляется через `/status-review`.

_Обновлено: 2026-06-19._

## Фаза

**Foundation → Стадия 1.** Репозиторий заскаффолен; кода пайплайна ещё нет.

## Текущие цели

**M1 — гейт Стадии 1 на аналитике** (первая видимая цель): разреженный чарт поверх
хиллшейда скрытой правды → `gates/stage1_sparse_over_truth.png`.
**M2 — тот же гейт на реальных публичных данных** (EMODnet DTM + NOAA ENC S-57) →
`gates/stage1_real_sparse_over_truth.png`.

Реальные данные — это вход + held-out truth для валидации, **не обучение** (leadline
детерминирован, ML тут нет). Аналитика идёт первой как офлайн-детерминированный CI-фикстур;
модули 006–009 source-agnostic, реальные данные проходят через те же модули.

Прогресс: **0 / 13 задач** (`001`–`013` в `backlog/new/`).

```
M1 (аналитика, офлайн):
[ ] 001 doc skeletons          [ ] 006 coarse contours
[ ] 002 cmake + test skeleton  [ ] 007 sparse soundings
[ ] 003 integer grid + geom    [ ] 008 DEPARE 10–20 + wall
[ ] 004 exact predicates       [ ] 009 render hillshade+overlay
[ ] 005 analytic seabed        [ ] 010 stage-1 gate + invariant  ← M1

M2 (реальные публичные данные):
[ ] 011 EMODnet/GEBCO DTM ingest
[ ] 012 NOAA ENC (S-57) real chart features
[ ] 013 stage-1 gate on real data + invariant     ← M2
```

## Что уже есть

- `BRIEF.md` (спека), `CLAUDE.md` (стиль/архитектура/процесс).
- Каркас каталогов: `src/ tools/ tests/ data/ gates/ backlog/`.
- Бэклог: 13 задач (M1: 001–010 аналитика, M2: 011–013 реальные данные) + `backlog/README.md`.
- Скилы: `/backlog-review`, `/status-review`, `/commit`.
- `docs/ROADMAP.md`, этот `STATUS.md`.
- GitHub: `blurman-ai/leadline` (private), коммит `f07a698`.

## Блокеры / ожидания

- Нет технических блокеров.
- **Ждём авторского «go»** на старт Стадии 1 (BRIEF §9): сначала задачи 001–004
  (docs + CMake + сетка + точные предикаты с тестами), затем 005–010.
- Открытый вопрос: лицензия (`LICENSE` ещё нет; BRIEF §5 хочет пермиссивную MIT/BSD).

## Следующий шаг

Взять `001` (или `002`) в `backlog/wip/` и начать. До первого кода пайплайна —
подтвердить план Стадии 1 с автором.
