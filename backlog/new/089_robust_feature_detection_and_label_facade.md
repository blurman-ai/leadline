# 089 — Робастная детекция фич на реальных данных (закрыть 064) + тонкий фасад BathyFeature

- Стадия: 4
- Модуль: GEOMORPH
- Сложность: hard
- Зависит от: 087 (negative result: BPI/TPI rejected), 088 (gradient_field),
  042/062/064/067 (существующая детекция + spike)
- Блокирует: 090

## Цель

042 «completed», но spike **064** показал массовый over-detect на реальном дне: `detectBankLifts`
~298 банок/тайл, max 1125, абсурдные амплитуды до **546 м** — потому что «плоский треугольник» сам
по себе НЕ критерий банки, а 062 показал, что одношкальная плановая кривизна банку не локализует.
**Сначала починить критерий на реальных данных, потом** свести разбросанную классификацию
(corridor / bank_pit / thalweg / wall_zdouble / curvature) в один **тонкий фасад** `BathyFeature`.
**НЕ оборачивать сломанный детектор в красивый фасад** — иначе фасад сломан вместе с ним.

## Архитектурная рамка: Geomorphons живут здесь, не в 087

087 зафиксировал отрицательный результат: BPI/TPI по k-ring не отделяет реальные формы от краёв,
стенок, перегибов и изобат. Поэтому 089 **не потребляет `bpiAt`** и не строит classifier вокруг BPI.

089 отвечает на вопрос «что это за форма?» и поэтому именно здесь должен жить **TIN-native
Geomorphon-like classifier**:
- class scores `Pit/Bank/Channel/Ridge/Slope/Flat/Unknown`;
- scale persistence;
- score margin / confidence;
- правило `Unknown` при слабом support, близких score или одностороннем сигнале;
- viewer diagnostics с расшифровкой решения.

Не смешивать уровни: 089 не заводит свой BPI и не маскирует BPI threshold как новый classifier.

## First visible facade slice (2026-06-24)

Сделан первый рабочий слой классификации **без BPI**:
- `src/geomorph/feature_label.{h,cpp}`: `BathyFeature` + thin `classifyFace(...)`.
- Старый `detectBankLifts` evidence не используется как итоговый `Pit/Bank`: он слишком шумный для
  фасада 089.
- Приоритеты: domain-frame/hull → `Unknown`; `Channel` через `classifyCorridor`; `Bank` через
  `bankMembershipAt` + ridge support; `Flat/Slope` только как внутренний fallback.
- `Wall` не возвращается из горизонтальной TIN-грани. В viewer он рисуется отдельной вертикальной
  curtain-геометрией из chart wall polyline.
- Viewer export рисует только итоговые слои `классификация/Bank|Channel|Wall`; диагностические
  `Pit/Ridge/Slope/Flat` не выводятся как результат, чтобы не плодить ложные срабатывания.
- Тесты: `feature_label_classifies_corridor_shapes`,
  `feature_label_does_not_turn_wall_faces_into_horizontal_wall`.

Текущий analytic viewer-export даёт:
`Wall=30, Bank=15, Channel=69`.
Проверка координат после bbox/hull-фильтра: у `Bank` больше нет рамки сцены (`x=0/1000`,
`y=1000`); `Wall` — вертикальная полоса `x=770`, `y=220..510`, `z≈0..24.76`.
Это ещё **не финальный score-based Geomorphon-like classifier**: нет score margin/confidence и нет
реального-tile regression. Но это уже видимый фасад классификации, не BPI и не старый
`bank_lift` over-detect.

## Сначала проверить (аудит прерван)

Прогнать детекцию на реальном тайле, **воспроизвести счёт 064** (банок/тайл, амплитуды), увидеть
over-detect глазами. Без этого не делать вывод «починили» ([[verify-on-real-data]], [[worst-case-not-average]]).

## Что сделать

- **Робастный критерий** (форк из 064, всё TIN-нативно): банка/яма требует НЕСКОЛЬКИХ признаков
  вместе, а не «плоской грани»:
  - замкнутость/частичное огибание контура (`contour_loop::stitchLoops`/`pointInLoop` — есть);
  - multi-scale shape/support evidence **без BPI**: локальная модель тренда, gradient field, curvature,
    corridor/thalweg evidence, angular support по TIN-neighborhood;
  - односторонний сигнал у границы downgrade → `Unknown`/low confidence, а не compact feature;
  - соундинг строго ВНУТРИ замкнутой петли (deep/shoal-bias — есть);
  - минимальная площадь/значимость рельефа над фоном.
- **TIN-native Geomorphon-like classifier** (НЕ raster-порт):
  - input: angular sector signs/support/balance, gradient field из 088, plan curvature/corridor evidence,
    local residual over trend;
  - scores: `pit`, `bank`, `channel`, `ridge`, `slope`, `flat`;
  - final label = argmax только если `maxScore >= minScore` и `maxScore-secondBest >= minScoreMargin`;
  - иначе `Unknown`;
  - thresholds derive from leadline data (percentiles/MAD/clicked validation), не из чужих таблиц.
- Пороги — **перцентильные/относительные** (не абсолютная глубина), стоп-флаги (тюнить только под
  per-region метрику, не «на глаз»).
- **Тонкий фасад** `src/geomorph/feature_label.{h,cpp}`: `enum class BathyFeature{Unknown,Flat,Slope,
  Bank,Pit,Channel,Ridge,Wall,Scarp}` + одна свободная функция `classifyFace(...)`, которая ТОЛЬКО
  диспетчит в существующие/починенные операторы (`faceSlope`/`gradient_field` 088, `classifyCorridor`,
  починенный bank/pit, wall-флаг DCEL). **НЕ god-класс** `BathymetricFeatureDetector`.
- **Wall ≠ синтез по порогу:** читать DCEL wall-флаг (стены = chart-фичи). `Scarp` по порогу
  склон+кривизна БЕЗ chart-стены = дискриминатор **032** (`needs-citation` стоп-флаг) → пока
  возвращать `Unknown`, не отгружать threshold-scarp.
- **Confidence (C5):** label несёт confidence от `bankMembershipAt` ∈[0,1] / `confidenceAt`.

## Гейт + тест (визуальное сравнение критериев — требование автора)

- **Гейт (/view):** раскраска граней по `BathyFeature` + слой «**старый критерий vs новый**» бок-о-бок
  на реальном тайле — видно, что over-detect 064 ушёл (банок единицы, не сотни), реальные банки/каналы
  остались. Diagnostics по выбранной вершине/грани: angular signs, angular coverage, sampling confidence,
  residual/trend, curvature/corridor evidence, per-class scores, final label, confidence.
- **Инвариант-тесты:** (1) синтетика: gaussian bump→Bank, −bump→Pit, channel→Channel, ridge→Ridge,
  plane→Slope, const→Flat, chart-wall→Wall; (2) **регресс на реальном тайле:** число банок < порога
  здравого смысла (не сотни), макс амплитуда в разумных пределах — **закрытие 064 как тест**, не как
  спайк; (3) one-sided contour-boundary artifact → `Unknown`/low confidence, не `Pit/Bank`; (4) clicked
  weak pit survives while boundary artifact goes `Unknown`; (5) детерминизм; (6) `classifyFace` зовёт
  существующие операторы, не пере-выводит кривизну (иначе граница неверна — стоп).

## Публичные источники

- Wood 1996 (морфометрия / closure); Calder & Mayer 2003 + IHO S-44
  (shoal/deep-bias); Fisher-Wood-Cheng 2004 multi-scale (через 062). Все уже в DECISIONS 2026-06-21.
- Geomorphons как публичный источник идей: Jasiewicz & Stepinski, 2013, *Geomorphons — a pattern
  recognition approach to classification and mapping of landforms*; GRASS GIS `r.geomorphon`; ESRI
  Geomorphon Landforms documentation. Оттуда брать только общую raster-идею: 8 directions, ternary
  signs, visibility angle, pattern recognition, landform templates.
- TIN-native adaptation (`angular sectors`, `k-ring shell`, `samplingConfidence`, `plusBalance`,
  `minusBalance`, score formulas) — **наша инженерная адаптация**, не цитируемый алгоритм из статьи.
- Фасад — политика консолидации проекта (не метод).

## Заметки clean-room

Методы публичны; растр нет (всё по DCEL/контур-графу); в фасаде ноль новой detection-математики;
confidence несётся (C5). Знак — глубина, не флипать.
Не искать литературу по `plusBalance`/`minusBalance`/`samplingConfidence`: это project-local terms.

## НЕ делать

- Не оборачивать сломанный критерий. Не `BathymetricFeatureDetector`-god-класс (12 deliverables).
- Не threshold-scarp (032). Не второй enum в core — если demo нужен, view-тип в `export/`.
- Не ресэмплить TIN в raster. Не транскрибировать чужие Geomorphons thresholds/templates как готовые
  правила для батиметрии.
