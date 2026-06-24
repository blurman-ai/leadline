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

## Категоризация тестов (2026-06-24)

Разнесение текущих тестов по трём корзинам (для решения, какие можно держать hard, а какие — диагностикой
до калибровки):

- **Чистые инварианты алгоритма (hard, не зависят от sparse-сцены):**
  - `cartographic_chart_test.cpp` (095, новые): роли точек, support-на-кромке/cartographic-внутри, канал+вне,
    разброс рельефа, не-регулярная-сетка, 5 м изобата ≠ стена. Устойчивые свойства новой постановки.
  - originals-exact / bracket / предикаты / детерминизм (по своим модулям) — без изменений.
- **Диагностические метрики (печатают числа, ассерт мягкий — `isfinite`/`>=0`/монотонность):**
  - `headline_geomorph_beats_naive_in_channel_and_bank` (RMSE-win снят, см. baseline ниже).
  - `surface_diag_finds_folds_and_slivers` (`geomorphBadFolds>=0`).
  - `carve_steiner_no_regression_on_seabed` (снят `violationsBefore>=1`).
  - `sliver_refine_fan_iter_reaches_fixed_point` (оставлена монотонность вместо fixed-point).
- **Budget/gate thresholds (зависят от synthetic-сцены, ВЕРНУТЬ после визуальной калибровки 095):**
  - региональные RMSE-budgets (channel/bank/wall/slope) — числа в baseline ниже;
  - стабильные fixture-сцены для sliver/carve, где false-barrier/fixed-point реально упражняются.

## Baseline numbers (замер 2026-06-24, headline_gate, 401², cartographic sparse)

| регион | n      | RMSE наив | RMSE геоморф | MAE наив | MAE геоморф | reduction |
|--------|--------|-----------|--------------|----------|-------------|-----------|
| channel| 24391  | 1.295     | 1.361        | 0.849    | 0.936       | −5.1 %    |
| bank   | 8307   | 0.532     | 0.673        | 0.425    | 0.545       | −26.4 %   |
| slope  | 125880 | 1.332     | 1.473        | 0.827    | 0.940       | −10.6 %   |
| wall   | 2223   | 3.796     | 3.614        | 3.280    | 3.068       | +4.8 %    |

На честном sparse-входе geomorph пока проигрывает наиву везде, кроме стены (см. JOURNEY 2026-06-24).
Это значит: hard-gate «geomorph beats naive» возвращать НЕЛЬЗЯ до реального улучшения слоя (083/085);
budget-гейты re-arm-ятся числами выше с запасом только ПОСЛЕ визуальной приёмки сцены 095.

## Статус

- Сделано: категоризация (выше) + baseline numbers (выше). `leadline_tests` зелёный.
- Открыто (после гейта 095): re-arm budget-гейтов; стабильные fixture-сцены sliver/carve.

