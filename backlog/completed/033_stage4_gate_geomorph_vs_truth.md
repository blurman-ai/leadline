# 033 — Гейт Стадии 4: заглавная фигура (наив vs геоморфология vs реальное дно) + headline-число снижения ошибки

- Стадия: 4
- Модуль: GATES
- Сложность: medium
- Зависит от: 029, 030, 031, 032
- Блокирует: Стадия 5

## Цель
Закрыть Стадию 4 заглавной фигурой проекта: три панели — наивная поверхность Стадии 3, геоморфология-обогащённая поверхность Стадии 4 и held-out реальное дно — с видимым confidence-оверлеем. Headline-число (снижение RMSE/mean-abs геоморфологии над наивной интерполяцией по регионам) доказывает, что слой геоморфологии оправдан, а не косметика. Это review-поверхность автора по §«Самопроверка».

## Что сделать
- **VALIDATE** (`src/validate/error_metrics.{h,cpp}`): по held-out DTM (НЕ self-validation) посчитать на одинаковой выборке точек запроса метрики `Rmse`, `MeanAbs`, `MaxAbs` для двух поверхностей — naive (Стадия 3) и geomorph (Стадия 4) — раздельно по регионам (channel / bank / slope / wall-neighbourhood; перечень регионов — параметр, не хардкод). API: `struct RegionError { rmse; meanAbs; maxAbs; nSamples; }` и `computeRegionErrors(surface, truth, regions) -> map<RegionId, RegionError>`. Выборка точек запроса детерминирована (фикс. порядок обхода граней DCEL), сэмплирование truth — билинейно из DTM **только как held-out правда**, никогда во вход пайплайна.
- **VALIDATE** (`src/validate/headline.{h,cpp}`): свести к headline-числу — относительное снижение ошибки `reduction = (rmse_naive − rmse_geomorph) / rmse_naive` глобально и по регионам. Экспорт компактного детерминированного JSON-сайдкара (`metrics.json`) для плоттера.
- **VALIDATE/тест**: reliability-проверка — бины confidence C против фактической |error| по held-out DTM (монотонность: выше C → ниже средняя ошибка), как защита от «красивого, но некалиброванного» поля (раздел 8.7).
- **GATES** (CLI-подкоманда или скрипт стадии): прогнать оба пайплайна на одном чарте+регионе, экспортировать TIN обеих поверхностей, per-vertex/per-face `C`, и `metrics.json`.
- **TOOLS** (`tools/plot_stage4_gate.py`): только чтение экспортов + отрисовка трёх панелей (naive | geomorph | truth) в одной палитре/диапазоне глубин, наложить confidence как прозрачность/штриховку (низкий C — штрих), вписать headline-число и пер-региональную таблицу. Python НЕ считает геометрию/метрики — только рисует уже посчитанное в C++.
- Записать в `TIMELOG.md` итерации стадии; гейт-картинку положить в `gates/`.

## Acceptance (DoD)
- **Видно на гейте:** три панели в общей шкале глубин; визуально geomorph несёт геоморфологию (русло/бровка/склон/стенка) и ближе к truth, чем naive; confidence-оверлей читается (штриховка в широких зазорах и вдоль синтетических тальвегов); на фигуре подписано headline-число (глобальное снижение RMSE) и пер-региональная разбивка.
- **Инвариант-тесты:**
  - BRACKET держится для geomorph-поверхности (синтетическая 12 м внутри 10–15; счётчик нарушений = 0).
  - CONSISTENCY: все исходные узлы/вершины контуров воспроизведены точно (нулевое отклонение) на обеих поверхностях.
  - HEADLINE: `rmse_geomorph < rmse_naive` глобально И снижение не отрицательно ни в одном заявленном регионе (иначе слой геоморфологии не оправдан — стоп-точка ревью).
  - RELIABILITY: средняя |error| монотонно не растёт с ростом бина C (калибровка confidence).
  - DETERMINISM: повторный прогон → байт-идентичные `metrics.json` и экспорт TIN.
- (правило проекта: стадия не существует без гейт-картинки И инвариант-теста — здесь это заглавная фигура + перечисленные ассерты)

## Публичные источники
- **Etherington, T.R. (2020).** Discrete natural neighbour interpolation with uncertainty using cross-validation error-distance fields. *PeerJ Computer Science*, 6, e282. DOI:10.7717/peerj-cs.282 (open access) — поле ошибки/«rate of error» и confidence без вариограммы; см. docs/GEOMORPHOLOGY_METHODS.md §8.4/§8.5.
- **Amante, C.J. & Eakins, B.W. (2016).** Accuracy of Interpolated Bathymetry in Digital Elevation Models. *J. Coastal Research*, 76(sp1), 123–133. DOI:10.2112/SI76-011 — валидация интерполированной батиметрии против held-out, ошибка растёт с distance/slope/curvature; §8.5.
- **Heuvelink, G.B.M. & Pebesma, E.J. (2002).** Is the ordinary kriging variance a proper measure of interpolation error? *Proc. 5th Int. Symp. Spatial Accuracy Assessment*, RMIT, 179–186 — обоснование reliability-проверки C против фактической ошибки (а не доверия дисперсии); §8.7.
- **Held-out правда:** EMODnet Bathymetry DTM 2024 / NOAA BlueTopo (NBS) / NCEI — docs/GEOMORPHOLOGY_METHODS.md §11 (таблица данных). Внимание к лицензии: **EMODnet не public domain** (CC BY 4.0 per-dataset — проверять metadata, нужна атрибуция); §11 / стоп-флаги §11.
- Раздел сводки метод→источник→стадия: docs/GEOMORPHOLOGY_METHODS.md §12 (строки «Cross-validation error-distance», «Held-out batimetry»).
- **needs-citation (стоп-точка):** конкретная функциональная форма и нормировки confidence-эвристики (`d_ref/κ_ref/ê_ref`) — инженерная композиция публичных драйверов ошибки, НЕ опубликованный метод; калибровать эмпирически по held-out DTM, не выдавать за чужой алгоритм (§8.6 стоп-флаг). Конкретный перечень/границы регионов и пороги «оправданности» снижения — тоже калибровка, не цитата.

## Заметки clean-room
- Все используемые методы публичные с DOI/URL (Etherington 2020 open-access; Amante & Eakins 2016 — NOAA/CIRES; Heuvelink & Pebesma 2002). Сравнение «naive vs geomorph vs truth» и относительное снижение RMSE — стандартная практика валидации, не чей-то проприетарный приём.
- Эта задача НЕ вставляет новых вершин — только измеряет и рисует уже построенные поверхности; инвариант «новые вершины строго внутри грани / на ограниченном ребре» обеспечивается стадиями 029–032 и здесь лишь проверяется (BRACKET/CONSISTENCY).
- TIN-only соблюдён: метрики считаются по запросам к TIN-поверхностям (per-face/half-edge обход); DTM-растр участвует **исключительно** как held-out правда для сэмплирования ошибки, никогда как первичная структура или вход пайплайна.
- Расстояния/нормировки confidence — метрика (double допустимо), но НЕ в топологических предикатах; orient2d/inCircle остаются точными целыми (§8.6).
- Детерминизм обязателен: фикс. порядок обхода DCEL для точек запроса, без wall-clock/несидированной случайности → байт-идентичные `metrics.json` и экспорт. Если headline-число отрицательно в каком-либо регионе — это не «провал теста для подгонки», а сигнал к ревью слоя геоморфологии (§«Самопроверка»).

## План (2026-06-23, агент A — headline-число)
Инфраструктура ЕСТЬ: `src/validate/error_metrics.{h,cpp}` (RMSE/meanAbs/maxAbs по регионам + reductionPct
naive vs geomorph, ValidationInput, regionOf). Задача — ПРОГНАТЬ её и сделать гейт+число.
- Held-out truth: `sampleSeabed` на ПЛОТНОЙ сетке (напр. 401×401) как «правда»; вход пайплайна — РАЗРЕЖЕННЫЕ
  контуры/соундинги из неё (как делает Stage-3/4). Наив = P1-поверхность Стадии-3; геоморф = Стадия-4.
- Сэмплить обе поверхности в точках плотной правды (вне исходных узлов — held-out), копить error_metrics по
  регионам (канал/банка/склон/стена/фон), вывести RMSE_naive, RMSE_geomorph, reduction% — HEADLINE.
- Гейт `tools/headline_gate.cpp` (стаб готов) + `tools/plot_headline.py`: карта |ошибки| naive vs geomorph
  бок-о-бок + барчарт reduction% по регионам. Число в stderr.
- Тест: на аналитике reduction% > 0 в канале/банке (геоморф окупается), детерминизм. Скептик: проверить 2-3
  точки руками (truth vs naive vs geomorph). Источник метрик — стандартные RMSE/MAE, не нужен внешний.
- МОЖНО править: src/validate/error_metrics.{h,cpp}, tools/headline_gate.cpp, tools/plot_headline.py, gates/.
  НЕЛЬЗЯ: CMakeLists/JOURNEY/DECISIONS (уже зарегистрировано; о новых нуждах — в отчёт), коммит.


## ✅ Завершено (2026-06-23)
Коммит c840090. HEADLINE: геоморф vs наив RMSE на held-out правде. Канал +24.96%, банка +43.45%, slope −8% (честно). Гейт gates/headline_analytic.png. 2 теста. Связь: error_metrics.
