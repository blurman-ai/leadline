# 024 — Per-face градиент / наклон / экспозиция над TIN

- Стадия: 4
- Модуль: GEOMORPH
- Сложность: medium
- Зависит от: Стадия 3
- Блокирует: 025, 026, 030

## Цель
Заложить фундамент Стадии 4: для каждой грани TIN из z трёх вершин восстановить вектор градиента кусочно-линейной поверхности и из него — наклон (град/%) и экспозицию (aspect). Дать опциональную агрегацию атрибутов на вершину (взвешивание площадью/углом) для гладкого поля. Это базовый слой, на котором стоят кривизна (025), сток (026) и геоморфо-валидация/гейт (030).

## Что сделать
- Новый модуль `src/geomorph/slope.{h,cpp}` (одна ответственность: per-face градиент/наклон/aspect + vertex-агрегация). Геоморфология считается ПО TIN, через DCEL/half-edge; растр не вводится.
- Структуры (passive data carriers, поля без подчёркивания):
  - `FaceSlope { double p, q;   // gradient (dz/dx, dz/dy), uphill, матем. оси
                 double slopeRad, slopeDeg, slopePct;
                 double aspectDeg; // компас downslope 0..360; -1 = flat
                 bool flat; }`
  - `VertexSlope { double slopeDeg; double aspectDeg; bool reliable; }`
- Per-face (основной путь, см. §2.2/§2.4):
  - Вершины грани в CCW (orient2d>0); нормаль `n = AB × AC` (формулы §2.2). z берём как есть, без округления.
  - Ориентировать вверх (`nz := |nz|` либо требовать CCW). `horiz = sqrt(nx²+ny²)`.
  - `slopeRad = atan2(horiz, nz)`; `slopePct = horiz/nz*100`; `p = -nx/nz`, `q = -ny/nz`.
  - aspect: одна конвенция (компас, downslope, азимут от севера по часовой) по формуле §2.2; всегда `atan2`, не `atan(ny/nx)`. Горизонтальная грань (`horiz==0`) → `flat=true, aspectDeg=-1`, `slope=0`.
  - API: `[[nodiscard]] FaceSlope faceSlope(const Dcel&, FaceHandle) noexcept;` и проход `void computeFaceSlopes(const Dcel&, std::vector<FaceSlope>& out);` — O(F), один проход, детерминированно.
  - Знаменатель `nz != 0` гарантирован невырожденностью грани в плане (orient2d≠0 от CDT) — не вводить защитный epsilon «на всякий случай»; вырожденную грань считать инвариантным нарушением (assert/диагностика), а не молча чинить.
- Vertex-агрегация (для гладкого поля, §2.5): обход 1-кольца через half-edge `he = twin(he).next`; `N(v) = normalize(Σ w_f · n̂_f)`. Стартовая схема весов — по углу при вершине (Thürmer–Wüthrich 1998) либо Max 1999 (рёбра **в квадрате**, см. §2.2); равные веса не брать (смещение к мелким граням). Незамкнутое 1-кольцо на constrained-ребре (берег/стенка/контур) — **не усреднять нормали через стенку**; `|N(v)|~0` (складка/седло) → `reliable=false`.
- Выбор конвенции aspect и весовой схемы vertex-нормали зафиксировать в `DECISIONS.md` (правило проекта из §2.6/§2.7).
- Плоттинг гейта — Python в `tools/` (только читает экспортированные per-face атрибуты и красит; геометрию/градиенты не считает). Экспорт атрибутов из C++.
- Размер: модуль один, но per-face и vertex — две ответственности; если коммит выходит за лимиты (≤~50 строк, ≤2 файла), **режется на под-задачи** (024a per-face + гейт/тест; 024b vertex-агрегация + тест).

## Acceptance (DoD)
- Гейт-картинка: TIN, грани закрашены по `slopeDeg` (наклон) и отдельная панель — `aspectDeg` циклической палитрой (flat-грани отдельным цветом, не ложным севером). Видно, что крутые грани — на склонах/стенках, пологие — на банке/русле; стрелки downslope согласованы с экспозицией. Скептик-проход перед показом: проверить руками 2–3 грани (вход z трёх вершин → ожидаемый slope/aspect).
- Инвариант-тест (`tests/slope_test.cpp`, `LL_TEST(...)`):
  - **Аналитика плоскости.** На грани известной плоскости `z = a*x + b*y + c` per-face градиент даёт ровно `(p,q)=(a,b)`, `slopeDeg`/`slopePct` совпадают с формулой (точное ожидание в пределах float-tol).
  - **Конвенция aspect.** Склон, падающий строго на восток → `aspectDeg ≈ 90`; на юг → ≈180 (тест из §2.8).
  - **Flat-грань.** Горизонтальная грань → `flat=true`, `aspectDeg=-1`, `slope=0` (никакого ложного 0=север).
  - **Ориентация.** CW-обход не инвертирует знак наклона/aspect (берём CCW или `nz:=|nz|`).
  - **Детерминизм.** Один и тот же TIN → байт-идентичный экспорт per-face атрибутов.
- (правило проекта: стадия не существует без гейт-картинки И инвариант-теста.)

## Публичные источники
- docs/GEOMORPHOLOGY_METHODS.md §2 «Наклон и экспозиция (slope / aspect) на TIN» — формулы §2.2, алгоритмы §2.4/§2.5, источники §2.6, clean-room §2.7, подводные камни §2.8.
- Per-face нормаль через cross product — общематематический факт геометрии плоскости (без авторских притязаний); подтверждён несколькими независимыми источниками (§2.7).
- **Thürmer, G. & Wüthrich, C.A. (1998).** Computing Vertex Normals from Polygonal Facets. *Journal of Graphics Tools*, 3(1), 43–46. DOI:10.1080/10867651.1998.10487487. (verified)
- **Max, N. (1999).** Weights for Computing Vertex Normals from Facet Normals. *Journal of Graphics Tools*, 4(2), 1–6. DOI:10.1080/10867651.1999.10487501; escholarship.org/uc/item/7657d8h3. (verified — формула с квадратами длин рёбер)
- **Jin, S., Lewis, R. & West, D. (2005).** A comparison of algorithms for vertex normal computation. *The Visual Computer*, 21(1–2), 71–82. DOI:10.1007/s00371-004-0271-1. (verified)
- **Pike, R.J., Evans, I.S. & Hengl, T. (2009).** Geomorphometry: A Brief Guide. В Hengl & Reuter (eds.), *Developments in Soil Science* 33, Elsevier. DOI:10.1016/S0166-2481(08)00001-9. (verified)
- **De Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis — Gradient, slope and aspect. spatialanalysisonline.com/HTML/gradient__slope_and_aspect.htm. (verified)
- **ESRI.** How Slope works — ArcGIS Pro Spatial Analyst. doc.esri.com/en/arcgis-pro/latest/tool-reference/spatial-analyst/how-slope-works.html. (verified — конвенция компасного aspect)
- ITC Living Textbook (U. Twente), ltb.itc.utwente.nl/498/concept/81723 — **uncertain**, только как концептуальная опора (вывод slope/aspect из TIN раскрыт слабо), не как первичный источник метода.
- Растровые Horn (1981, DOI:10.1109/PROC.1981.11918) и Zevenbergen–Thorne (1987, DOI:10.1002/esp.3290120107) — **не** для этой задачи; только held-out DTM в валидации (030), здесь не использовать.

## Заметки clean-room
- Метод публичный: per-face нормаль через cross product — базовая геометрия плоскости; взвешивание vertex-нормалей — опубликовано в *Journal of Graphics Tools* (Thürmer–Wüthrich 1998, Max 1999). Источника-затычки не требуется, needs-citation нет.
- TIN-only соблюдён: всё считается ПО граням/half-edge DCEL, растр как первичная структура не вводится. Растровые Horn/ZT строго в стороне (только валидация).
- Новые вершины эта задача **не создаёт** — работает на уже построенном TIN Стадии 3; инвариант «новые вершины только внутри граней / на ограниченных рёбрах» к ней неприменим напрямую, но не нарушается.
- slope/aspect — float-атрибуты, не предикаты; точные предикаты остаются только для топологии CDT. Знаменатель `nz≠0` обеспечен orient2d≠0 от CDT — без epsilon-тюнинга (запрещён конституцией проекта).
- Логика в C++, плоттинг в Python (tools/), Python геометрию/градиенты не считает.

Путь файла: /home/localadm/projects/leadline/backlog/new/024-geomorph-per-face-slope-aspect.md
