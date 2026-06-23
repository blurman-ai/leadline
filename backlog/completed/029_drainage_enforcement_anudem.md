# 029 — Drainage enforcement: продавливание ложных ям и врезание тальвегов (ANUDEM-style carving по TIN)

- Стадия: 4
- Модуль: GEOMORPH
- Сложность: hard
- Зависит от: 028
- Блокирует: 030, 033

## Цель
Гарантировать непрерывный нисходящий сток по дну: убрать ложные (spurious) ямы, оставшиеся после интерполяции/контуринга, врезав монотонно-нисходящие тальвеги от каждой ложной ямы к нижнему выходу. Работаем строго по TIN (half-edge), исходные узлы чарта неприкосновенны, новые понижаемые вершины — только Steiner-вершины внутри граней / на ограниченных рёбрах. Метод — публично описанный ANUDEM descending-chain (Hutchinson 1989; Hutchinson, Xu & Stein 2011).

## Что сделать
- Новый модуль `src/geomorph/drainage_enforce.{h,cpp}` — одна ответственность: carving ложных ям. Не трогать `cdt`/`dcel`/`predicates`.
- API (узкая поверхность над DCEL):
  - `struct EnforceParams { int64_t toleranceQ; /* в quantized-единицах глубины */ int maxBreachLen; int64_t maxBreachDepthQ; bool allowFillFallback = false; };`
  - `struct CarvedChain { std::vector<VertexId> path; std::vector<HalfEdgeId> markedEdges; ConfidenceTag conf; };`
  - `[[nodiscard]] EnforceResult enforceDrainage(Dcel& tin, const CriticalPoints& cp, const EnforceParams& p);` где `EnforceResult` несёт счётчики (pits до/после, carved/skipped) и список `CarvedChain` для гейта.
- Зависимость от 028 (critical-point pass): использовать готовую классификацию pit/saddle/peak (alternation count, CCW-обход 1-кольца half-edge — раздел 6.2/6.3 досье). Не дублировать классификатор; если 028 даёт `CriticalPoints`, потреблять его.
- Алгоритм (раздел 6.4 досье, ANUDEM-style carving — рекомендуемый):
  1. Фильтр pits: spurious, если узел не помечен как объявленная реальная котловина (real basin). Реальные ямы — оставить.
  2. Для каждой spurious pit `s` искать обходом half-edge **lowest saddle** на ободе водосбора, ведущий к строго нижней вершине/outlet/границе (поиск по критическим точкам + monotone front, как ANUDEM; priority-queue по ключу `(z, vertexIndex)` для детерминизма).
  3. Построить descending chain `s → saddle → outlet`. Вставлять **только новые Steiner-вершины строго внутри граней или на ограниченные рёбра** (через API вставки из `cdt`/`dcel`; никаких сконструированных точек пересечения). Исходные узлы — ZERO tolerance, не двигать.
  4. Опустить цепочку к монотонному профилю: `z'[node] = max(z_target[node], z_orig[node] − toleranceQ)`; ограничить `maxBreachDepthQ`/`maxBreachLen` и **DEPARE-bracket** (тальвег 12 м между контурами 10 и 15 м остаётся в [10,15]). Если монотонность требует противоречить данным сверх tolerance/bracket — **пропустить** (оставить pit) и пометить низкой confidence.
  5. Пометить carved-тальвег как constrained immutable break-edges (re-триангуляция их не флипает).
  6. Re-pit-pass: повторно классифицировать; вернуть счётчики.
- Знак-конвенция (раздел 6.7): дно глубже = ниже. **Filling запрещён по умолчанию** — он поднимает дно (мельчает), анти-консервативно. Дефолт — carving. `allowFillFallback` оставить выключенным; fill не реализовывать в этой задаче (вынести в отдельную под-задачу, если понадобится).
- Confidence: вдоль синтетически врезанных тальвегов эмитить **низкую** confidence (вход для слоя 030); конкретный вес — взять из общего confidence-модуля, не выдумывать здесь.
- Детерминизм: priority-queue с явным tie-break по `vertexIndex`; никакого hash-order. Один вход + одни параметры → байт-идентичный набор carved-вершин/рёбер.
- Плоттинг — отдельный Python в `tools/` (читает экспортированные carved-цепочки и pit-маркеры, только рисует; геометрию не считает).
- Размер: модуль на одной ответственности. Если carving descending-chain + flat-edge rectification (Garbrecht–Martz 1997, раздел 6.4) перерастают лимит коммита — **нарезать на под-задачи**: (а) pit-фильтр + lowest-saddle поиск; (б) построение/понижение descending chain + bracket-clamp + constrained-маркировка; (в) flat-edge rectification отдельно.

## Acceptance (DoD)
- **Гейт-картинка** (вклад в гейт Стадии 4): TIN с подсвеченными spurious pits ДО и наложенными врезанными тальвегами ПОСЛЕ; видно, что ложные ямы исчезли, а тальвеги идут монотонно вниз к outlet и не пересекают ограниченные контуры. Реальные котловины остались нетронутыми.
- **Инвариант-тесты** (`tests/drainage_enforce_test.cpp`, harness `LL_TEST`):
  - *Spurious-pit reduction:* на фикстуре с заведомо ложной ямой (канал с искусственным локальным минимумом) `pitsAfter < pitsBefore`, реальная котловина сохранена.
  - *Consistency / zero-tolerance:* каждый исходный узел чарта воспроизведён точно (нулевое отклонение глубины) после carving.
  - *Bracket:* любая врезанная тальвег-вершина численно остаётся в DEPARE-bracket исходных контуров (12 м не покидает [10,15]); число нарушений = 0.
  - *Monotonicity:* по каждой carved-цепочке профиль монотонно нисходящий до outlet.
  - *Determinism:* повторный прогон даёт байт-идентичный набор carved-вершин/рёбер.
- (Правило проекта: стадия не существует без гейт-картинки И инвариант-теста.)

## Публичные источники
- **Hutchinson, M.F. (1989).** A new procedure for gridding elevation and stream line data with automatic removal of spurious pits. *J. Hydrology*, 106(3–4), 211–232. DOI:10.1016/0022-1694(89)90073-5. (verified)
- **Hutchinson, M.F., Xu, T. & Stein, J.A. (2011).** Recent Progress in the ANUDEM Elevation Gridding Procedure. *Geomorphometry 2011*, 19–22. geomorphometry.org/uploads/pdf/pdf2011/HutchinsonXu2011geomorphometry.pdf. (verified — «lowest adjacent saddle / descending chain condition / elevation tolerance» прочитано verbatim)
- **ESRI.** How Topo to Raster works. (verified — независимое публичное описание ANUDEM, Tolerance 1) — использовать как второй независимый источник метода вместо проприетарного кода.
- **Soille, P., Vogt, J. & Colombo, R. (2003).** Carving and adaptive drainage enforcement of grid DEMs. *WRR*, 39(12), 1366. DOI:10.1029/2002WR001879. (verified) — для breaching/carving-fallback.
- **Lindsay, J.B. (2016).** Efficient hybrid breaching-filling sink removal… *Hydrological Processes*, 30(6), 846–857. DOI:10.1002/hyp.10648. (verified) — least-cost breach / гибрид.
- **Zhang, F., Zhou, Q., Li, Q., Wu, G. & Liu, J. (2018).** An enhanced approach for surface flow routing over drainage-constrained TINs. *Transactions in GIS*, 22(1), 43–57. DOI:10.1111/tgis.12294. (verified — ближайший опубликованный прецедент drainage enforcement именно на TIN; первый автор Fangli Zhang, том/страницы 22(1):43–57)
- **Garbrecht, J. & Martz, L.W. (1997).** The assignment of drainage direction over flat surfaces… *J. Hydrology*, 193(1–4), 204–213. DOI:10.1016/S0022-1694(96)03138-1. (verified) — для flat-edge rectification (если выделяется в под-задачу).
- **Barnes, R., Lehman, C. & Mulla, D. (2014).** Priority-Flood… *Computers & Geosciences*, 62, 117–127. DOI:10.1016/j.cageo.2013.04.024. (verified — работает на irregular meshes, может carve).
- **Planchon, O. & Darboux, F. (2002).** A fast, simple and versatile algorithm to fill the depressions of DEMs. *CATENA*, 46(2–3), 159–176. DOI:10.1016/S0341-8162(01)00164-3. (verified — приведён как fill-контраст; в leadline fill по умолчанию неуместен).
- Полный контекст и TIN-адаптация: `docs/GEOMORPHOLOGY_METHODS.md` §6 (6.2 критерии pit/saddle, 6.4 ANUDEM-style carving по TIN, 6.6 clean-room, 6.7 подводные камни).
- **needs-citation (стоп-точки):** конкретный confidence-вес для синтетических тальвегов и любая частная Steiner-эвристика понижения — если не находят прямой публичной цитаты, STOP и спросить (раздел 6.6 trip-wire), не выдумывать. Фирменные термины Moretti–Orlandini 2023 («LANDMARK», «average rejunction length») здесь не использовать без сверки по open-access PDF.

## Заметки clean-room
- Метод публичный: ANUDEM descending-chain документирован самим автором (Hutchinson 1989; Hutchinson, Xu & Stein 2011) И независимо в публичной документации ESRI — работаем от ЭТИХ описаний, не от проприетарного ANUDEM-кода. Каждый шаг carving трассируется к цитате; шаг без источника — STOP.
- **TIN-only соблюдён:** никакого растра/грида как первичной структуры; pit/saddle классификация и трассировка цепочек — по граням и 1-кольцам half-edge (per-face/half-edge).
- **Новые вершины — строго внутри граней или на ограниченных рёбрах** (Steiner-вершины через API `cdt`/`dcel`); никаких сконструированных точек пересечения, никакого snap-rounding (v1). Carved-тальвег фиксируется как constrained immutable break-edge, чтобы re-триангуляция его не флипала (защита от Steiner-explosion, раздел 6.7).
- **Исходные узлы чарта — ZERO tolerance**, не двигаются и воспроизводятся точно; опускаются только вставленные тальвег-вершины, и только в пределах DEPARE-bracket — гарантия непротиворечия чарту (advisory-framing). Over-carving («quarry») ограничивается `maxBreachDepthQ`/`maxBreachLen`; при превышении — оставить pit + низкая confidence, не форсировать.
- Точные предикаты (`__int128`) наследуются из `predicates`/`cdt`; этот модуль их не дублирует и не подменяет epsilon-логикой.

## План (2026-06-23, агент B — carving тальвегов)
Тальвеги извлекаются (028, `traceNetworkPruned`). Задача — вставить их в TIN как constrained break-edges и
CARVE (НЕ fill — досье §6.2), не двигая исходные узлы.
- Новый модуль `src/geomorph/carve.{h,cpp}` (стаб готов). Вход: TinField/Dcel + сеть SurfacePath (каналы).
  Выход: CdtInput с тальвег-рёбрами помеченными constrained (immutable break-edges) + carved-глубиной.
- Carving (ANUDEM descending-chain, досье §6.2): форсировать монотонный спуск вдоль тальвега, опуская ТОЛЬКО
  вставленные тальвег-вершины в пределах tolerance; ИСХОДНЫЕ узлы — нулевой tolerance (не двигать, ZERO
  deviation); carved-глубина остаётся в DEPARE-bracket (12 м между контурами 10/15 не выходит из [10,15]).
- На этой стадии тальвег идёт ПО существующим рёбрам/вершинам TIN (028 traceNetwork) — пометить эти рёбра
  constrained; вставку новых вершин (Steiner на тальвеге) НЕ делать (за рамки, отдельный шаг). filling запрещён.
- Тест (`tests/carve_test.cpp`, стаб готов): исходные узлы не сдвинуты (нулевая девиация); монотонность
  глубины вдоль carved-тальвега; bracket держится; детерминизм. Гейт `tools/carve_gate.cpp` (стаб): профиль
  глубины вдоль тальвега до/после carving. Скептик: 2-3 вершины руками.
- Источники: Hutchinson (1989) ANUDEM; досье §6.2. Точные предикаты для знаковых решений; clean-room — формулы,
  не код. МОЖНО править: src/geomorph/carve.{h,cpp}, tests/carve_test.cpp, tools/carve_gate.cpp, gates/.
  НЕЛЬЗЯ: CMakeLists/JOURNEY/DECISIONS, ядро (cdt/dcel/predicates/thalweg), коммит.

## План (2026-06-23, агент 029-шаг2 — Steiner-carving)
Шаг 1 готов (carve.{h,cpp}: пометка рёбер constrained + ANUDEM-диагностика ложных барьеров, коммит b8e22ba).
ОТКРЫТО: реально УСТРАНЯТЬ ложные барьеры — вставлять Steiner-вершины на тальвеге и опускать их в tolerance/
bracket (НЕ двигая исходные узлы). Сначала ОЦЕНИ carve.{h,cpp}+тест. Используй IncrementalDelaunay::insertVertex
(cdt.h) для вставки строго внутри грани/на constrained-ребре, exact-предикаты. carved-глубина: монотонный
спуск, опускать ТОЛЬКО вставленные, в DEPARE-bracket, filling запрещён. Tolerance без публичной цитаты → STOP.
Тест: ложный барьер устранён (монотонность after, nViolations→0), исходные ZERO deviation, bracket, детерминизм.
Гейт carve_gate до/после. МОЖНО: carve.{h,cpp}, carve_test, carve_gate, plot_carve.py, gates/. НЕЛЬЗЯ: CMake/
JOURNEY/DECISIONS/ядро, коммит. Clean-room: ANUDEM Hutchinson 1989, формулы не код.


## ✅ Завершено (2026-06-23)
Коммиты b8e22ba(диагностика)+f9d47d4(Steiner breach). carveThalwegsSteiner: 2 Steiner в обход барьера, bent 1→0; реальное дно — пропуск при пересечении контура (честно). Оригиналы ZERO deviation, bracket. Гейт carve_analytic. Полное устранение на плотном чарте — открытый шаг (трассировка обхода по граням).
