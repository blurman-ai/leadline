# ROADMAP

Дорожная карта leadline. Описывает **scope и текущий фокус**, не галочки сделанного
(сделанное — в `git` + `TIMELOG.md`). Полное описание стадий — [BRIEF.md §6](../BRIEF.md).

---

## Current focus

**Фаза: Стадия 4 — advisory surface + morphology, не “geomorph beats P1”.**
Стадии 1–3 закрыты. Главный pivot: P1 на constrained Delaunay TIN оказался сильной базой; попытки
сглаживать/аппроксимировать его не дают гарантированного RMSE-выигрыша. Поэтому v1-позиционирование:
**chart-preserving advisory layer** для simulation/appraisal, с C1/display surface, confidence и честной
валидацией. RMSE-таблица остаётся, но не является обещанием победы над P1.

**Product path v1:** sparse chart → CDT/DCEL/walls → P1 baseline → C1/display surface (сейчас
Clough-Tocher + tension) → confidence → probe/viewer gate → held-out validation. Этот путь должен быть
простым, объяснимым и не смешанным с лабораторными гипотезами.

**Experiment path:** DDT, sliver/off-center refinement, MLS/TangentBlend, skeleton/thalweg, Hormann,
error-driven placement и feature-labeling — отдельные гипотезы. Они проходят через тест + визуальный
гейт + kill-criterion, прежде чем стать частью product path.

**Сейчас:** закрыть product-блокеры вокруг стены и наблюдаемости:
094 (wall-aware source contours у break-line), 085 (интерактивный probe/viewer gate), затем 083
(contour-skeleton + sounding-anchor thalweg как первичный channel path).

*Почему так шли:* BRIEF §4 — аналитическое дно это офлайн-фолбэк для детерминированного теста
(одни параметры → байт-идентичный результат, известный ответ для инвариантов), когда домен
скачивания недоступен в build-env. Конвейерные модули **source-agnostic** — реальные данные
идут через те же модули, меняется только источник. Это не «обучение»: leadline детерминирован,
реальные данные — вход + held-out truth для валидации, не обучающая выборка.

---

## Стадии (scope)

Каждая стадия закрывается **только** своей гейт-картинкой в `gates/` (CLAUDE.md).

- **Стадия 1 — Ingest + sparse-source (один чарт, без пересечений).** ← M1.
  Из плотной правды строим разреженный вход на целочисленной сетке. *Gate:* вход над
  хиллшейдом правды.
- **Стадия 2 — CDT + break-edges + стены.** Открывается модулем точных предикатов (004).
  *Gate:* сырой TIN, стены выделены, ничего не «течёт» через стену.
- **Стадия 3 — Базовая интерполяция + контуринг («наивная» ссылка).** *Gate:* до/после —
  редкий вход vs наивные сгущённые изобаты рядом с правдой (видны террасы/артефакты).
- **Стадия 4 — Advisory surface + morphology над TIN.** C1/display surface, confidence,
  feature/morphology layers, honest validation. *Gate:* viewer/probe + truth/naive/advisory/confidence;
  не обещать автоматический RMSE-win над P1.
- **Стадия 5 — Routing-демо (три режима).** raw / naive / advisory-confidence на одной
  области 10–20, draft 12.5, с видимой неопределённостью. *Gate:* три-режимная панель.
- **Стадия 6 — Валидация + ассеты статьи.** RMSE/mean-abs/max vs правда; таблица метрик;
  per-stage лог времени/итераций.

## Вне scope v1 (designed-around, не начинать)

Multi-chart overlay/clipping; ECDIS/S-102 authoritative navigation; production
«hydrographer's look» (BRIEF §8.3). Snap≤1 клетка уже разрешён только как явно зафиксированный
v2-relax для отдельных refinement-задач, не как общий silent-resample policy.

---

## Контракт документов

ROADMAP = scope + current focus. Конкретные сделанные пункты — `git`/`TIMELOG.md`.
Снимок «где мы сейчас» — [STATUS.md](../STATUS.md). Очередь задач — [backlog/](../backlog/).
Расхождение между этим файлом и реальностью ловит `/status-review`.
