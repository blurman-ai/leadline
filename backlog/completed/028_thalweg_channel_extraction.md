# 028 — Извлечение тальвегов / русловой сети из TIN (channels + banks)

- Стадия: 4
- Модуль: GEOMORPH
- Сложность: hard
- Зависит от: 025, 027
- Блокирует: 029, 030

## Цель
Извлечь сеть тальвегов (русел/жёлобов) и двойственную им сеть гребней (банок/валов) **по TIN**: из накопления стока выше порога и по конвергентной плановой кривизне долин. Это ядро интереса проекта — именно сеть тальвегов отличает геоморфологичную реконструкцию дна от наивной интерполяции Стадии 3. Линии трассируются по граням, недисперсно (без зубцов), сшиваются в граф и кладутся в TIN как constrained break-edges для последующего carving (029) и валидации (030).

## Что сделать
Одна ответственность: **детекция + трассировка + сшивка тальвег/гребень-сети по TIN**. Drainage-enforcement/carving (вставка Steiner-вершин, опускание профиля, ANUDEM) — отдельная задача 029, здесь только извлечение линий и пометка их как constrained. Если оценка превысит лимит коммита (≤~50 строк, ≤2 файла, 1 модуль) — резать на под-задачи: (а) критические точки + классификация; (б) трассировка слоуплайнов по граням; (в) сшивка/прунинг/сглаживание.

- Новый модуль `src/geomorph/thalweg.{h,cpp}` (русловая сеть) поверх существующих per-face gradient / accumulation (025) и plan-curvature (027). Не трогать `cdt`/`dcel`/`predicates` — только потреблять их интерфейсы.
- **Критические точки (Морс) обходом 1-кольца half-edge:**
  - `isPit(v) = ∀u∈1-ring: z[u] > z[v]` (строго; равенство → flat, отдельная ветка).
  - Saddle через alternation-count: циклически упорядочить 1-кольцо (CCW по half-edge), `sign_i = sign(z[u_i]-z[v])`, `isSaddle(v) = flips ≥ 4` (regular=2, экстремум=0). Детерминированный tie-break при равных высотах.
  - API: `struct CriticalPoint { VertexId v; enum class Kind {Pit, Saddle, Peak, Regular} kind; }`; `std::vector<CriticalPoint> classifyCritical(const Tin&)`.
- **Трассировка тальвегов по граням (недисперсно):** из каждого седла выпустить две линии наискорейшего спуска (тальвеги к питам) и две наискорейшего подъёма (гребни к пикам). Слоуплайн ⊥ горизонталям, ведётся по per-face aspect грани (D8-LTD-аналог по граням: выбирать продолжение, минимизирующее **накопленное** поперечное отклонение `Σ|TD_i|` от направления ската — Orlandini–Moretti), а **не** пост-сглаживанием. Промежуточные точки трассы — кандидаты-узлы строго внутри грани / на ребре; на этой стадии они только описывают полилинию, фактическая вставка Steiner-вершин — в 029.
- **Двойной критерий тальвега:** (1) накопление стока `A(c) ≥ A_threshold` из 025; (2) конвергентная плановая кривизна `κc < 0` из 027 (знаковую конвенцию — глубже = ниже — пинить в одном месте и проверить на аналитическом канале). Гребень — двойственно: дивергенция `κc > 0` + dispersal-area `≥ S_c`.
- **Сшивка в сеть и прунинг:** связать сегменты тальвегов седло↔пит и гребни седло↔пик в граф (course lines / ridge lines, Cayley–Maxwell); прунинг по значимости: тальвег если `drainage_area ≥ A_c`, гребень если `dispersal_area ≥ S_c` (Moretti–Orlandini). API: `struct ThalwegNetwork { std::vector<Polyline> channels, ridges; }`.
- **Сглаживание без зубцов — только новых узлов трассы**, с проверкой exact `orient2d`, что точка осталась внутри своей грани и не пересекла constrained-ребро (исходные узлы не трогаем).
- **Эндорейные бассейны** соединять через spilling-saddle на уровне топологии графа — рельеф здесь не менять (любая правка высот — это уже 029).
- Пометить итоговые линии как constrained immutable break-edges TIN (флаг, без ре-триангуляции на этой стадии).
- **Confidence** на сегмент: выше при большей drainage area, ниже на шумной кривизне / разреженности (для гейта 030 — прозрачность/штриховка).
- Плоттер `tools/plot_thalweg.py`: читает **экспортированную** сеть (узлы + полилинии + confidence), рисует поверх изобат Стадии 3. Никакой геометрии в Python — только отрисовка.

## Acceptance (DoD)
- **Вклад в гейт Стадии 4** (картинка): на аналитическом тест-дне (канал + банка + склон + причальная стенка из CLAUDE.md) поверх изобат Стадии 3 видна сеть тальвегов, идущая **по дну канала**, и гребень **по верху банки**; линии гладкие (без D8-зубцов); confidence показана прозрачностью. Показать чувствительность к `A_threshold` (2–3 значения густоты) — отмечено в досье как обязательное для гейта.
- **Инвариант-тесты (`tests/thalweg_test.cpp`, `LL_TEST`):**
  - На аналитическом дне с одним каналом: ≥1 тальвег извлечён, его вершины лежат в зоне `κc<0` и его поперечная координата близка к оси канала (проверить 2–3 конкретные точки вручную, вход→ожидаемый выход, а не только сводку).
  - **Determinism:** один вход → байт-идентичный экспорт сети (узлы, порядок полилиний, confidence). Детерминированный tie-break сёдел.
  - **Containment:** каждый новый узел трассы строго внутри своей грани / на ребре по exact `orient2d`; ни один не пересекает constrained-ребро; исходные узлы не сдвинуты (нулевое отклонение).
  - **Saddle classifier:** на фикстуре с известным седлом (monkey-saddle/плоские грани в т.ч.) alternation-count даёт верный Kind.
- Правило проекта: стадия не существует без гейт-картинки **И** инвариант-теста.

## Публичные источники
Все из досье `docs/GEOMORPHOLOGY_METHODS.md` §6.5, §3.6 (только `verified`):
- **Cayley, A. (1859).** On Contour and Slope Lines. *Phil. Mag.* 18(120), 264–268. DOI:10.1080/14786445908642760. (course/ridge lines)
- **Maxwell, J.C. (1870).** On Hills and Dales. *Phil. Mag.* 40(269), 421–427. DOI:10.1080/14786447008640422.
- **Pfaltz, J.L. (1976).** Surface Networks. *Geographical Analysis* 8(1), 77–93. DOI:10.1111/j.1538-4632.1976.tb00530.x.
- **Werner, C. (1988).** Formal analysis of ridge and channel patterns. *Annals AAG* 78(2), 253–270. DOI:10.1111/j.1467-8306.1988.tb00206.x.
- **Peucker, T.K. & Douglas, D.H. (1975).** Detection of surface-specific points by local parallel processing. *CG&IP* 4(4), 375–387. DOI:10.1016/0146-664X(75)90005-2. (seed/топологический порядок сети)
- **Orlandini, S. et al. (2003).** Path-based methods for nondispersive drainage directions. *WRR* 39(6), 1144. DOI:10.1029/2002WR001639. (D8-LTD)
- **Orlandini, S. & Moretti, G. (2014).** Analytical basis for determining slope lines in grid DEMs. *WRR* 50(1), 526–539. DOI:10.1002/2013WR014606. (гладкий тальвег без зубцов)
- **Moretti, G. & Orlandini, S. (2023).** Thalweg and Ridge Network Extraction From Unaltered Topographic Data. *JGR: Earth Surface* 128, e2022JF006943. DOI:10.1029/2022JF006943 (CC-BY). **Стоп-точка:** фирменные термины («LANDMARK», «average rejunction length») и точное определение тальвега paywall-не подтверждены verbatim — сверить по open-access PDF на idrologia.unimore.it **перед** их использованием в коде/доках.
- **Hooshyar, M. et al. (2016).** Valley and channel networks extraction based on local topographic curvature. *WRR* 52(10), 8081–8102. DOI:10.1002/2015WR018479. (двойной критерий curvature+accumulation)
- **Montgomery & Dietrich (1989).** Source areas, drainage density, channel initiation. *WRR* 25(8), 1907–1918. DOI:10.1029/WR025i008p01907. (порог инициации русла)
- **Pelletier, J.D. (2013).** A robust, two-parameter method for drainage networks. *WRR* 49(1), 75–89. DOI:10.1029/2012WR012452.
- Плановая/тангенциальная кривизна (знак = долина vs гребень): атрибутировать **Krcho (1991)** / **Mitášová & Hofierka (1993)**, *Math. Geology* — **не** Zevenbergen–Thorne (досье §6.5, уточнение атрибуции).

## Заметки clean-room
- Все методы публичные, рецензируемые, широко переизложены в open-source (GRASS, WhiteboxTools, TopoToolbox). Pit/saddle классификация, слоуплайны по граням, D8-LTD — стандарт.
- **TIN-only соблюдён:** критические точки и трассировка — обходом half-edge / per-face aspect, без растра как первичной структуры (растровый DTM — только held-out правда в 030).
- **Новые узлы — строго внутри граней / на constrained-рёбрах**, проверено exact `orient2d`; исходные соундинги/контуры immutable (ZERO tolerance). Никаких сконструированных пересечений в v1.
- **Trip-wire:** каждый шаг трассируется к цитате выше. Конкретная эвристика confidence-веса/Steiner на трассе **без источника → STOP, needs-citation**, не выдумывать. Депрессии: растровый depression-filling запрещён (правит чарт) → spilling-saddle на уровне топологии. Историчные Cayley 1859 / Maxwell 1870 целиком не прочитаны (содержание через Pike/Evans/Hengl 2009) — не цитировать verbatim.

Файл готов: `/home/localadm/projects/leadline/backlog/new/028-thalweg-network-extraction.md` (предложенное имя; содержимое — выше).

## План (2026-06-23, агент 028b — гладкая трассировка)
Ядро 028 готово (traceNetworkPruned, prominence+curvature; ридж-в-русле починен, §50). ОТКРЫТО: гладкая
недисперсная трассировка по граням (без D8-зубцов). Сначала ОЦЕНИ текущее состояние (прочитай thalweg.{h,cpp},
JOURNEY §50/§53). Реализуй face-based слоуплайн с минимизацией накопленного поперечного отклонения Σ|TD|
(Orlandini-Moretti 2014, D8-LTD; досье §6.2). Новые точки трассы — строго внутри граней / на рёбрах, exact
orient2d containment, оригиналы immutable. Тест: трасса глаже (меньше изломов угла) на аналитическом канале;
containment; детерминизм. Гейт: thalweg_render до/после. МОЖНО: thalweg.{h,cpp}, thalweg_test, thalweg_render,
plot_thalweg.py, gates/. НЕЛЬЗЯ: CMake/JOURNEY/DECISIONS/ядро(cdt/dcel/predicates), коммит.


## ✅ Завершено (2026-06-23)
Коммиты d3efec3(ридж-фикс §50)+6a1ed23(028b гладкая). smoothNetwork D8-LTD: зубчатость −49%, containment orient2d, оригиналы immutable. prominence+curvature прунинг. Гейты thalweg_analytic/_smooth. Значимость Moretti-Orlandini подключена (eaa8a4b, redundant с prominence — JOURNEY §53).
