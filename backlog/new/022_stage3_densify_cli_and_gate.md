# 022 — densify-CLI + .iso + гейт Стадии 3

- Стадия: 3
- Модуль: TOOLS / GATES
- Сложность: medium
- Зависит от: 020, 021
- Блокирует: —

## Цель

Видимый гейт Стадии 3: **до/после/правда** — редкий вход vs наивные сгущённые изобаты vs
правда; нарочно видны террасы/изломы (мотивация Стадии 4).

## Что сделать

- Команда `leadline densify <chart> <out.iso> [interval]`: readChart → cdtInputFromChart →
  delaunayConstrained → resolveWallNodeDepth → buildTinField → `contourLevels` на тонких уровнях
  строго МЕЖДУ source-уровнями (default 1 м) → `writeIso`.
- Формат `.iso` (как writeTin): `ISO scale ox oy`, затем на уровень `L <level> <n>` и `n` строк
  `ax ay bx by` (double, world через scale/origin). Несшитые отрезки.
- `tools/render_stage3.py` (plotting-only): панель A — source-контуры+стены из `.chart`;
  B — плотные `.iso` поверх бледного TIN-каркаса, стены чёрные (видны террасы, НЕТ мелкого
  кольца у стены); C — `contour()` правды `truth.grid` на тех же уровнях (гладкая ссылка, gate-only).

## Acceptance (DoD)

- `gates/stage3_naive_isobaths.png` собран; B заметно более угловат, чем C (если B гладок как
  C — это баг, не успех). У стены нет «бычьего глаза».
- Densify-уровни не совпадают с source-уровнями (чистый контраст до/после).
- **Скептик-проход до показа:** руками 2–3 (грань,уровень), violations=0 по счётчику, изобаты
  правильно вложены между source-контурами. **Гейт отсматривает автор** — Стадия 4 не стартует.

## Публичные источники

— (рендер; plotting-only). Метод — DECISIONS 2026-06-20.

## Заметки clean-room

Truth — только для панели C (held-out валидация), не вход пайплайна.
