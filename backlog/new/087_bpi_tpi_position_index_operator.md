# 087 — BPI/TPI по TIN k-ring: отклонён как основа детекции

- Стадия: 4
- Модуль: GEOMORPH
- Итог: rejected spike / negative result
- Блокирует: нет; вывод для 089 — **не использовать BPI как основу feature detection**

## Решение после visual/data gate (2026-06-24)

`bpiAt`/TPI по k-ring **не оставляем в коде** как рабочую технологию. Формула `z − mean(k-ring)`
математически определена, но на нашей TIN-сцене даёт неверный сигнал для задачи: края сцены, причальная
стенка, край канала и отдельные изобаты получают более сильные BPI-срабатывания, чем реальные слабые
формы. Это не просто плохой threshold — сам scalar signal не отделяет нужный класс объектов.

Проверенный симптом:

| что | BPI | итог |
|---|---:|---|
| реальная слабая яма | ≈0.75 | BPI-only пропускает |
| ложная точка у границы/изобаты | ≈1.04–1.78 | BPI-only помечает как feature |

## Что сделано

- Убран `position_index.{h,cpp}` из сборки.
- Удалены тесты `position_index_test.cpp`.
- Убран BPI viewer layer и `window.LEADLINE_BPI` click-diagnostic export.
- `bank_pit` возвращён на прежнюю локальную apex-vs-level логику до нормальной замены в 089.

## Вывод для 089

089 должен идти через новую feature-classification технологию, а не через BPI:

- Не возвращать `bpiAt` как “descriptor для 089”.
- Не рисовать BPI-only или BPI+support как feature layer.
- Не чинить это порогами: измеренная проблема в сигнале, а не в одном числе threshold.
- Если использовать Geomorphons-like подход, он должен быть полноценным classifier-ом с support,
  score margin, confidence и `Unknown`, а не прикрытием для BPI.

## Clean-room

TPI/BPI как метод публичен, но на текущей TIN/DCEL постановке проекта оказался непригоден для robust
feature detection. Растр не вводить. Чужие thresholds/templates не транскрибировать.
