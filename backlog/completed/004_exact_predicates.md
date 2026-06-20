# 004 — Точные предикаты orient2d / incircle + тесты на exactness

- Стадия: 0 (foundation, технический фундамент — BRIEF §9 "First action")
- Модуль: PREDICATES
- Сложность: hard
- Зависит от: 003
- Блокирует: Стадию 2 (CDT). Для гейта Стадии 1 не на критическом пути, но §9 требует первым.

## Цель

Дать математически точный знак `orient2d` и `incircle` на целочисленных координатах —
бедрок корректности CDT. Никаких double/epsilon (BRIEF §2).

## Что сделать

- `orient2d` через знак детерминанта в `__int128` (целые координаты).
- `incircle` — точный знак; если диапазон требует — big-int (boost::multiprecision,
  записать в THIRD_PARTY) или Shewchuk `predicates.c` (public domain).
- Решение «__int128 vs Shewchuk vs big-int» зафиксировать в DECISIONS.md с источником.

## Acceptance (DoD)

- Юнит-тесты на near-collinear / длинных рёбрах, где `double` **переворачивает знак** —
  точный предикат даёт верный знак. Включить пары, ломающие наивный double (как в
  Kettner et al.).
- Все тесты зелёные; ни одной ветки на эпсилонах.

## Публичные источники

Shewchuk 1997 *Adaptive Precision Floating-Point Arithmetic and Fast Robust Geometric
Predicates*; Kettner et al. *Classroom Examples of Robustness Problems in Geometric
Computations*. (BRIEF §2–§3.)

## Заметки clean-room

Точные предикаты — public/standard, легально чисто и технически чище наивного
double-подхода. Если для incircle не найдётся публичного пути под нужный диапазон — STOP.

---

## Результат (выполнено 2026-06-19)
- **Реализовано:** src/predicates.{h,cpp} — `orient2d`, `inCircle` в `__int128`.
- **Как работает:** знак целочисленного детерминанта; точно при `|coord| <= kGridMax`.
- **Проверено:** tests/predicates_test.cpp (6 тестов), ключевые: `orient2d_exact_where_double_loses_sign` (наивный double→0.0, точный→+1) и `incircle_large_scale_is_exact` (k=2^29: on/in/out по 1 единице, где double не представляет k²=2⁵⁸).
- **Диагностика:** при `|coord| > kGridMax` возможен overflow → ассерт в `Quantizer` ловит на входе; future — big-int (boost::multiprecision).
