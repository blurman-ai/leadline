# 096 — Перенастроить quality/RMSE budgets под cartographic sparse input

- Стадия: tests / validation
- Модуль: TESTS / VALIDATE / GEOMORPH
- Сложность: medium
- Статус: new
- Открыто: 2026-06-24
- Связано: 095, 086, 063, 038

## Контекст

После перехода synthetic chart от регулярных DEM-соундингов к cartographic sparse input часть старых тестов
перестала быть корректной как hard gate. Эти тесты были откалиброваны на прежней постановке, где наивный TIN
получал регулярную подсказку из DEM. Теперь DEM/truth должен быть oracle, а не source.

## Временно ослаблено

- `carve_steiner_no_regression_on_seabed`: убран budget `violationsBefore >= 1`, потому что выбранный узел
  больше не обязан быть false-barrier на новой sparse-сцене.
- `sliver_refine_fan_iter_reaches_fixed_point`: старый fixed-point за один 30-pass запуск больше не инвариант
  на новой геометрии; оставлена проверка валидного монотонного прогона.
- `headline_geomorph_beats_naive_in_channel_and_bank`: строгий RMSE-win budget снят до новой региональной
  калибровки.
- `surface_diag_finds_folds_and_slivers`: ожидание `geomorphBadFolds > 0` снято, потому что `0` bad folds
  может быть улучшением, а не провалом.

## Что сделать

- Разделить тесты на:
  - чистые инварианты алгоритма;
  - диагностические метрики;
  - budget/gate thresholds, зависящие от synthetic scene.
- Для cartographic sparse input заново задать региональные budgets:
  - channel;
  - bank/shoal;
  - wall/quay;
  - smooth slope.
- Для sliver/carve выбрать стабильные fixture-сцены, где false-barrier/fixed-point действительно упражняются,
  а не зависят от случайной текущей synthetic-карты.
- Вернуть hard gates только после визуальной и численной калибровки.

## Гейт

- `leadline_tests` зеленый.
- Есть отдельный отчет/комментарий с новыми baseline numbers.
- Новые hard assertions проверяют устойчивые свойства новой постановки, а не старую регулярную DEM-сетку.

