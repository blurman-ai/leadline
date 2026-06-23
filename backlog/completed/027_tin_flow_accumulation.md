# 027 — Накопление стока и порог инициации русла по TIN

- Стадия: 4
- Модуль: GEOMORPH
- Сложность: hard
- Зависит от: 026
- Блокирует: 028

## Цель
Посчитать накопление стока (upslope contributing area) и удельную водосборную площадь (SCA) по триангулированной сети, обходом граней TIN в топологическом порядке (от верхов вниз), и по slope-area-порогу (Montgomery–Dietrich) выделить грани-кандидаты «русла». Это вход для тальвегов/трассировки (028) и слой геоморфологии, который должен «зарабатывать» снижением ошибки относительно наивной интерполяции (Стадия 3).

## Что сделать
- Опереться на направление стока из 026 (per-face steepest-descent / D-инфинити-доли по shared half-edge); накопление НЕ пересчитывает направления, а потребляет flow-веса `P_ki`.
- `src/geomorph/flow_accum.{h,cpp}` — отдельная ответственность «накопление по DAG»:
  - Построить flow-DAG поверх существующего DCEL: узлы = грани TIN, направленное ребро `k→i` с весом `P_ki` при спилле через shared half-edge (DCEL `twin`/`next` → O(1) адъяцентность). Не вводить сторонний graph-тип — adjacency = сам DCEL + index-handles (`vector`).
  - Δ-вклад грани: `Δ_i` = площадь треугольника через точный `orient2d` (`2A_T = orient2d`), вес нагрузки `r_i=1` (contributing area).
  - Master recursion (Tarboton & Baker 2008, eq.3): `A_i = r_i·Δ_i + Σ_{k:P_ki>0} P_ki·A_k`.
  - Топологический обход Kahn (peeling по indegree-0): confluence-грань эмитится ТОЛЬКО после всех контрибьюторов. Детерминированный порядок очереди (сортировка по face-index, не hash-order) → байт-идентичный выход.
  - Ацикличность: back-edge = закрытая депрессия (scour pit/basin) → пометить `sink` + низкая confidence, **не** растровый fill.
  - Flat/near-zero-gradient грани: tie-break детерминированный по index, через EXACT `orient2d`, без epsilon.
  - SCA `a_i = A_i / b_i`, где `b_i` — длина out-flow shared-edge (Moore et al. 1991, a=A/b); определить `b` консистентно для TIN и зафиксировать выбор в комментарии/DECISIONS.
- `src/geomorph/channel_init.{h,cpp}` — отдельная ответственность «порог русла»:
  - Slope-area форма Montgomery–Dietrich 1992 verbatim: `(A/b)·S² = C`, полоса `25 м < (A/b)S² < 200 м`; `S_i` — модуль per-face градиента из 026 (глубина вместо высоты, downslope = глубже).
  - Грань помечается `channel` при `(A/b)S² ≥ C` (C — параметр, дефолт из полосы; зафиксировать значение детерминированно).
- Экспорт per-face `A_i`, `a_i`, `S_i`, флагов `channel`/`sink` в данные для Python-плоттера (логика в C++; Python только рисует).
- Если multi-downslope-edge split понадобится сверх D-инфинити-долей из 026 — это **под-задача**: точные веса split в FFN за пейволлом, см. стоп-флаг ниже; не вшивать сюда.

## Acceptance (DoD)
- Вклад в гейт Стадии 4: по TIN отрисованы грани, окрашенные по `log(A)`/SCA, с выделенными `channel`-гранями (где `(A/b)S²` превышает порог) и помеченными `sink`-гранями. Видно, что накопление концентрируется в тальвегах/каналах, а не размазано, и что русла лежат в депрессиях рельефа, а не на банках.
- Инвариант-тесты (стадия не существует без гейта И теста):
  - **Conservation:** на ацикличном фикстуре сумма по «листьям-стокам» = суммарной площади всех граней (`Σ A_outlet = Σ Δ`), вклад массы не теряется и не дублируется; `Σ_j P_ij = 1`, `0 ≤ P_ij ≤ 1`.
  - **Топопорядок:** на синтетическом склоне (channel+bank+slope) у грани ниже по течению `A` строго ≥ суммы `A` её контрибьюторов + собственной Δ; ручная проверка 2–3 конкретных confluence (вход→ожидаемый A).
  - **Детерминизм:** два прогона на одном фикстуре → байт-идентичный экспорт `A/a/S/флаги`.
  - **Порог:** на фикстуре с заданными `A,b,S` грань помечается `channel` ровно при `(A/b)S² ≥ C` (граничные случаи по обе стороны).
  - **Sink:** искусственно внесённая закрытая депрессия даёт флаг `sink`, а не зацикливание/зависание обхода.

## Публичные источники
- Tarboton, D.G. & Baker, M.E. (2008). Towards an Algebra for Terrain-Based Flow Analysis. Innovations in GIS 13, CRC Press. DOI:10.1201/9781420055504; full text hydrology.usu.edu/dtarb/TarbotonBakerFinal.pdf. (verified — master recursion eq.3, conservation eq.1, применимость к grid/TIN/contour verbatim.)
- Rheinwalt, A., Goswami, B. & Bookhagen, B. (2019). A Network-Based Flow Accumulation Algorithm for Point Clouds: Facet-Flow Networks (FFNs). JGR: Earth Surface, 124, 2013–2033. DOI:10.1029/2018JF004827. (verified — TIN-native per-facet gradient + shared-edge SCA + топологическое накопление; confluence ждёт все вклады.)
- Moore, I.D., Grayson, R.B. & Ladson, A.R. (1991). Digital terrain modelling. Hydrological Processes, 5(1), 3–30. DOI:10.1002/hyp.3360050103. (verified — SCA a=A/b.)
- Montgomery, D.R. & Dietrich, W.E. (1992). Channel Initiation and the Problem of Landscape Scale. Science, 255(5046), 826–830. DOI:10.1126/science.255.5046.826. (verified — eq.5/6, полоса 25–200 м прочитаны verbatim.)
- Montgomery, D.R. & Dietrich, W.E. (1988). Where do channels begin? Nature, 336(6196), 232–234. DOI:10.1038/336232a0. (verified — обобщённый slope-area A·S^θ.)
- Tarboton, D.G. (1997). A new method for the determination of flow directions and contributing areas in grid DEMs. (verified — per-facet slope vector eq.1–3, основа направления из 026.)
- Подробности и формулы verbatim: docs/GEOMORPHOLOGY_METHODS.md §5 (накопление + порог русла).
- (Constant-stream-drop порог Tarboton, Bras & Rodriguez-Iturbe 1991, DOI:10.1002/hyp.3360050107 — verified, но объективный выбор A_t выносится в отдельную под-задачу, не здесь.)

## Заметки clean-room
- Все методы — учебниковая публичная гидрология (TauDEM, GRASS r.watershed, SAGA, RichDEM десятилетиями open-source); код TauDEM/RichDEM/SAGA **не** копировать (GPL), только опубликованные формулы.
- TIN-only соблюдён: накопление считается ПО TIN (per-face Δ через точный orient2d, half-edge адъяцентность через DCEL); **никакого растра** ради «заимствования» D8/D-inf 3×3-окна — это ресемплинг чарта, запрещено.
- Точные предикаты: площади граней и tie-break на flat-гранях — через EXACT orient2d, без epsilon/long double. Новые вершины эта задача **не** вставляет (только разметка существующих граней) — инвариант «новые вершины строго внутри грани / на ограниченном ребре» не нарушается.
- **Стоп-флаг (needs-citation):** точные веса multi-downslope-edge split внутри FFN были за пейволлом и НЕ прочитаны verbatim. Если потребуется split сверх D-инфинити-долей из 026 — либо достать полный текст Rheinwalt 2019, либо спроектировать split из первых принципов (проекция steepest-descent вектора на выходные рёбра, вес по длине ребра) и цитировать ИМЕННО эту конструкцию, не выдавая за формулу из статьи. Это стоп-точка для отдельной под-задачи, не для этого коммита.
- Депрессии на дне реальны (scour pits, basins): back-edge → флаг sink + низкая confidence, **не** заполнение (fill — растровый приём).

Файл задачи: `/home/localadm/projects/leadline/backlog/new/027-geomorph-flow-accumulation-channel-threshold.md`


## ✅ Завершено (2026-06-23)
Коммиты a039bd9→a5ce396. Priority-Flood (Barnes 2014) + breach (no-fill); тальвег отслеживается (top-A 20м от оси), sink 957→25. channel_init slope-area. Гейт gates/flow_accum_analytic.png. Контролируется: 026. Источники: DECISIONS.
