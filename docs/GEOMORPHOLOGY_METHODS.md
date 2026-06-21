# GEOMORPHOLOGY_METHODS.md — Техническое досье методов геоморфологии и интерполяции по TIN

> Рабочий справочник для Стадий 3–5 leadline. Где этот файл и `BRIEF.md`
> расходятся — `BRIEF.md` главнее. Названия статей и формулы — как в оригинале
> (англ. не переводим). Каждый нетривиальный метод снабжён публичным источником
> с проверяемым DOI/URL; источники, которые при верификации помечены как
> `uncertain`, отмечены здесь явно. Источники, отклонённые при верификации
> (`rejected`), исключены, а соответствующие пробелы вынесены в стоп-флаги.

---

## 1. Введение

### 1.1. Scope

Документ собирает методы для слоёв, которые leadline строит ПОВЕРХ построенной
триангуляции (Стадия 3 — интерполяция/контуринг; Стадия 4 — геоморфология;
Стадия 5 — routing):

- наклон и экспозиция (slope / aspect);
- кривизна поверхности (profile / plan / tangential) и детекция гребней/долин;
- направление стока (D8 / D-infinity / steepest-descent по TIN);
- накопление стока и порог инициации русла;
- тальвеги / русловая сеть;
- drainage enforcement / удаление ложных ям (ANUDEM-вдохновлённый carving);
- анизотропная (направленная) интерполяция вдоль склона;
- поле confidence (неопределённости);
- интерполяция на гранях TIN;
- контуринг (извлечение изобат) из TIN;
- публичные данные (батиметрия-правда + AIS).

### 1.2. Ограничение TIN-only — почему не растр

Поверхность в leadline — **только TIN** (нерегулярная триангуляция Делоне с
ограничениями). Регулярный растр/grid как первичная структура **запрещён по
построению**: он бы ресемплил чарт, то есть нарушил инвариант Consistency
(исходные соундинги/вершины контуров воспроизводятся точно, без округления и
передискретизации). Плотный DTM (EMODnet/GEBCO/BlueTopo) присутствует
**исключительно** как held-out правда для валидации, никогда как вход пайплайна.

Практическое следствие, проходящее через весь документ: каждый растровый метод
(Horn 1981, Zevenbergen–Thorne 1987, D8, D-infinity, marching squares,
priority-flood) приводится только для двух целей:

1. как **аналог для сравнения / валидации** против held-out DTM;
2. как источник **формулы**, которая переносится на реальную грань TIN
   (per-face градиент, обход half-edge), а не на окно 3×3.

Везде, где метод определён «на окне 3×3», в подразделе «алгоритм (TIN)»
описана замена окна на: per-face градиент кусочно-линейной поверхности +
обход 1-кольца через half-edge DCEL + топологический порядок по высоте/глубине.

### 1.3. Clean-room принцип

Каждый нетривиальный метод обязан иметь публичный источник (статья, учебник,
стандарт) с проверяемым DOI/URL. Методы без источника не берём. Точные предикаты
(`orient2d` / `inCircle`) остаются целочисленными (`__int128`) и нужны для
**топологии** (CDT, сторона ребра, попадание в грань); метрики поверхности
(slope, кривизна, веса интерполяции) считаются в floating point ПОСЛЕ того, как
точная топология зафиксирована. Смешивать роли запрещено — это возвращает тот
самый float-robustness баг, который проект запрещает.

**Стоп-флаги (clean-room):** где источник по теме отклонён при верификации или
конкретный под-шаг не имеет публичной цитаты, метод помечен как «общая
экспертиза без специфической цитаты» либо как открытый вопрос. Такие места —
сигнал автору остановиться и найти источник, **не выдумывать**.

### 1.4. Advisory-framing

leadline — **не** навигационный продукт и не выдаёт авторитетных глубин.
Синтетическая глубина — advisory-реконструкция для симуляции/оценки,
валидируемая против held-out батиметрии. Каждый depth-bearing выход несёт
поле **confidence** (раздел 9) и показывает его (прозрачность/штриховка там, где
интерполяция наименее надёжна). Ни один выход (код, комментарии, фигуры, статья)
не должен дрейфовать в сторону «достоверной глубины».

---

## 2. Наклон и экспозиция (slope / aspect) на TIN

### 2.1. Определения

- **Slope (наклон)** — угол между касательной плоскостью поверхности и
  горизонталью; максимальный уклон. Градусы (0..90), проценты
  (`tan(slope)*100`) или радианы.
- **Aspect (экспозиция)** — компасный азимут проекции вектора наискорейшего
  **спуска** на горизонталь; 0..360°, 0 = север, по часовой. Для горизонтальных
  граней aspect не определён (кодировать `-1`, не `0`).
- **Gradient vector** — `(dz/dx, dz/dy) = (p, q)`; указывает в сторону
  наискорейшего **подъёма**; величина `sqrt(p²+q²) = tan(slope)`.
- **Per-face** — атрибут на одной грани; на грани slope/aspect **константны**
  (кусочно-планарная поверхность). Это ключевое отличие от растра, где они
  меняются гладко.
- **Vertex-based** — атрибут на вершине, агрегацией нормалей инцидентных граней
  (1-кольцо через half-edge).

### 2.2. Формулы

**Нормаль грани (cross product) — основной TIN-метод.** Для грани с вершинами
`A=(x1,y1,z1), B, C`:

```
AB = B - A,  AC = C - A,  n = AB × AC:
  nx = (y2-y1)(z3-z1) - (y3-y1)(z2-z1)
  ny = (z2-z1)(x3-x1) - (z3-z1)(x2-x1)
  nz = (x2-x1)(y3-y1) - (x3-x1)(y2-y1)
```

`nz` есть удвоенная знаковая план-площадь = `orient2d(A,B,C)`. Ориентировать
вверх (nz>0); если грань горизонтальна (nx=ny=0) — slope=0, aspect undefined.

**Slope/aspect из нормали (per-face):**

```
horiz      = sqrt(nx² + ny²)
slope_rad  = atan2(horiz, nz)          # = arccos(nz/|n|)
slope_pct  = (horiz / nz) * 100
aspect_rad = atan2(ny, nx)             # uphill в матем. осях
downslope  = atan2(-ny, -nx)
```

Эквивалентно плоскости `z = a*x + b*y + c`: `p = a = -nx/nz`, `q = b = -ny/nz`,
`slope = atan(sqrt(p²+q²))`. Знаменатель `nz != 0` гарантирован невырожденностью
грани в плане (`orient2d != 0`), обеспеченной CDT. **Всегда `atan2`**, не
`atan(ny/nx)`.

**Конвертация aspect в компас (ESRI/GIS, downslope, азимут от севера по
часовой):**

```
aspect_math = atan2(q, -p);  if < 0: += 2π
aspect_deg  = aspect_math * 180/π
compass     = (450 - aspect_deg) mod 360       # 0=N, 90=E, 180=S, 270=W
flat (horiz==0): aspect = -1
```

Конвенций несколько (матем. vs компас; uphill vs downslope) — **выбрать одну и
задокументировать в `DECISIONS.md`**, держать во всём пайплайне.

**Vertex-нормаль (агрегация на вершину).** Для вершины v с инцидентными гранями
f (обход half-edge): `N(v) = normalize( Σ_f w_f · n̂_f )`. Схемы весов `w_f`:

| # | Схема | Вес `w_f` | Источник |
|---|-------|-----------|----------|
| 1 | равные | `1` | базовая |
| 2 | по площади | `Area(f)` | mesh-стандарт |
| 3 | по углу при вершине | `θ_f(v)` | Thürmer–Wüthrich 1998 |
| 4 | Max 1999 | `sin(α_i) / (|V_i|² · |V_{i+1}|²)` | Max 1999 |

**ВАЖНО (верификация Max 1999):** в оригинале длины рёбер **в квадрате**
(`|V_i|² · |V_{i+1}|²`), а не в первой степени. Принцип — «больший вес меньшим
граням». На неравномерном TIN из чарта (густые соундинги vs редкие
densified-вершины) угловое/Max-взвешивание точнее равного и площадного;
рекомендуется минимум сравнить.

### 2.3. Растровые аналоги (только для валидации против held-out DTM)

**Horn (1981), 3-order finite difference, окно 3×3 (a..i, e — центр):**

```
dz/dx = ((c + 2f + i) - (a + 2d + g)) / (8·dx)
dz/dy = ((g + 2h + i) - (a + 2b + c)) / (8·dy)
slope_deg = atan(sqrt((dz/dx)²+(dz/dy)²)) * 180/π
```

Дефолт ArcGIS Spatial Analyst и `gdaldem`; лучше на шероховатом рельефе.

**Zevenbergen–Thorne (1987), частичный квартик, 9 точек, шаг L:**

```
G = dz/dx = (z6 - z4)/(2L);  H = dz/dy = (z2 - z8)/(2L)
slope = atan(sqrt(G²+H²));  aspect = atan2(H, -G)
```

Лучше на гладком рельефе. **Оба — ТОЛЬКО к held-out DTM, не к чарту.**

### 2.4. Алгоритм (TIN, per-face — основной)

1. Для каждой грани взять вершины A,B,C в CCW-обходе (orient2d>0).
2. Рёбра AB, AC; нормаль `n = AB × AC`. Координаты (x,y,z) — как есть, без
   округления.
3. Ориентировать вверх (nz>0); горизонтальная грань → slope=0, aspect=-1.
4. `horiz`, `slope_rad/deg/pct`, `aspect` по формулам.
5. Записать per-face атрибуты (slope_deg, slope_pct, aspect_deg, gradient=(p,q)).
6. Прикрепить confidence: грани на **вставленных** (densified) вершинах менее
   достоверны, чем на исходных соундингах — пометить весом/флагом.

Сложность O(F), один проход, детерминированно.

### 2.5. Алгоритм (TIN, vertex — для гладкого поля)

1. Взять исходящий half-edge `he0` вершины v.
2. Обойти 1-кольцо: `he = he0; do { f = face(he); accumulate w_f·n̂_f;
   he = twin(he).next; } while (he != he0)`.
3. Выбрать схему весов (площадь / угол / Max-1999).
4. `N(v) = normalize(sum)`; `|N(v)|~0` (складка/седло) → пометить ненадёжной.
5. slope/aspect вершины из `N(v)` теми же формулами.
6. Незамкнутое 1-кольцо (вершина на границе/constrained-ребре — берег, стенка):
   обход останавливается на граничном half-edge без twin; усреднять нормали
   **через стенку нельзя** (там реальный обрыв).

Сложность O(Σ deg(v)) = O(F).

### 2.6. Публичные источники

- **Horn, B.K.P. (1981).** Hill Shading and the Reflectance Map. *Proceedings of
  the IEEE*, 69(1), 14–47. DOI:10.1109/PROC.1981.11918. (verified)
- **Zevenbergen, L.W. & Thorne, C.R. (1987).** Quantitative analysis of land
  surface topography. *Earth Surface Processes and Landforms*, 12(1), 47–56.
  DOI:10.1002/esp.3290120107. (verified)
- **Thürmer, G. & Wüthrich, C.A. (1998).** Computing Vertex Normals from
  Polygonal Facets. *Journal of Graphics Tools*, 3(1), 43–46.
  DOI:10.1080/10867651.1998.10487487. (verified)
- **Max, N. (1999).** Weights for Computing Vertex Normals from Facet Normals.
  *Journal of Graphics Tools*, 4(2), 1–6. DOI:10.1080/10867651.1999.10487501;
  eScholarship escholarship.org/uc/item/7657d8h3. (verified — формула с
  квадратами рёбер, см. 2.2)
- **Jin, S., Lewis, R. & West, D. (2005).** A comparison of algorithms for
  vertex normal computation. *The Visual Computer*, 21(1–2), 71–82.
  DOI:10.1007/s00371-004-0271-1; preprint
  users.tricity.wsu.edu/~bobl/personal/mypubs/**2005**_vertnorm_tvc.pdf
  (год в имени файла — 2005, не 2003). (verified)
- **ESRI.** How Slope works — ArcGIS Pro Spatial Analyst.
  doc.esri.com/en/arcgis-pro/latest/tool-reference/spatial-analyst/how-slope-works.html.
  (verified)
- **GDAL.** `gdaldem` (Horn / Zevenbergen-Thorne modes).
  gdal.org/en/stable/programs/gdaldem.html. (verified)
- **Pike, R.J., Evans, I.S. & Hengl, T. (2009).** Geomorphometry: A Brief Guide.
  Ch. 1 в Hengl & Reuter (eds.), *Developments in Soil Science* 33, Elsevier.
  DOI:10.1016/S0166-2481(08)00001-9. (verified — цитировать главу как
  Pike, Evans & Hengl 2009)
- **de Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis —
  Gradient, slope and aspect. spatialanalysisonline.com/HTML/gradient__slope_and_aspect.htm.
  (verified — первый автор «De Smith»)
- **OneStopGIS** — Terrain Analysis: Approximation Methods for Slope and Aspect
  (TIN plane-fit; cross-product нормаль). (verified)
- **ITC Living Textbook** (U. Twente) — TIN; slope/aspect from TIN.
  ltb.itc.utwente.nl/498/concept/81723. (**uncertain** — базовый тезис
  подтверждён, но вывод slope/aspect раскрыт слабо; как концептуальная опора.)

### 2.7. Clean-room заметка

Per-face нормаль через cross product — общематематический факт (геометрия
плоскости), без авторских притязаний, подтверждён несколькими независимыми
источниками. Horn 1981 и ZT 1987 — канонические рецензируемые статьи,
реализованы в GDAL/ArcGIS десятилетиями; патентов на формулы нет. Взвешивание
нормалей (Max 1999, Thürmer–Wüthrich 1998) опубликовано в *Journal of Graphics
Tools*. Растровые Horn/ZT — **только** к held-out DTM. Зафиксировать в
`DECISIONS.md`: (а) конвенцию aspect; (б) весовую схему vertex-нормали;
(в) разделение «TIN-метрики = пайплайн / растровые = только валидация».

### 2.8. Подводные камни

- На грани slope/aspect **константны** → поле наклона разрывно на рёбрах. Для
  гладкости (geomorph/routing) — vertex-based; не ждать от per-face гладких
  изолиний наклона.
- `atan(ny/nx)` ломается при nx=0 и теряет квадрант → **всегда atan2**. Плоская
  грань → aspect = -1 (не 0 = ложный север).
- Путаница конвенций aspect (uphill/downslope; матем./компас). Выбрать одну,
  покрыть тестом (склон на восток → aspect=90).
- CW-обход вершин → nz<0 → инверсия slope/aspect. Брать CCW или `nz := |nz|`.
- Равные веса при vertex-агрегации смещают к мелким граням → угловое/Max-1999.
- Sliver-грани CDT дают шумную нормаль (малый ненулевой nz) → наклон зашкаливает;
  Max-1999 частично гасит, альтернатива — флаг низкой confidence.
- Constrained-рёбра (контуры/берег/стенка) разрывают 1-кольцо — не усреднять
  нормали через стенку.
- slope/aspect — **float-атрибуты**, не точные предикаты. Предикаты — для
  топологии CDT.
- Процент уклона = `tan(slope)*100`; на стенках → ∞ (slope→90°), ограничивать.
- Aspect-ошибка циклична: при сравнении с DTM усреднять
  `min(|da|, 360-|da|)`, маскировать плоские.

---

## 3. Кривизна поверхности + детекция гребней/долин

### 3.1. Определения

- **Profile curvature κp** (longitudinal / normal slope-line) — кривизна в
  вертикальной плоскости вдоль градиента (down-slope); скорость изменения наклона
  вдоль линии наискорейшего спуска. κp<0 = вогнутая вверх (склон выполаживается).
- **Plan / contour curvature κc** (planform) — кривизна проекции горизонтали;
  конвергенция/дивергенция потока. **κc<0 = долина/тальвег (конвергентно),
  κc>0 = гребень/банка (дивергентно).** Главный дискриминатор каналов/банок.
- **Tangential κt** — как plan, но как нормальное сечение (плоскость нормали и
  касательной к горизонтали ⊥∇f). Отличается от κc слоуп-зависимым множителем.
- **Streamline curvature κs** — кривизна линии тока в плане.
- **κH = (κ1+κ2)/2** (mean), **κG = κ1·κ2** (Gaussian); **κ1≥κ2** — principal
  curvatures (собств. значения shape operator), **e1,e2** — principal directions.
- **A_Mixed** — per-vertex смешанная Вороной-площадь нормировки (Meyer 2003):
  circumcentric для неострых треугольников, area/2 или area/4 для острых.
- **Ridge/valley** — геометрически: экстремум principal curvature вдоль своей
  principal direction (Ohtake–Belyaev–Seidel); геоморфометрически: линии
  локально-экстремальной plan-кривизны (κc>0 гребни, κc<0 долины).
- **Surface-specific points (Peucker–Douglas)** — peaks/pits/passes(сёдла)/точки
  ridge/channel из знакового паттерна перепадов к соседям.

### 3.2. Формулы

**Slope/aspect из градиента:** `S = sqrt(fx²+fy²)`, `φ = atan2(fy, fx)`.

**Profile (Peckham 2011, Cartesian):**

```
κp = -S⁻² · (fx²·fxx + 2·fx·fy·fxy + fy²·fyy)
```

(для 3D-streamline нормальной версии знаменатель ×`(1+S²)^(3/2)`.)

**Plan / contour (Peckham 2011) — главный для каналов/банок:**

```
κc = -S⁻³ · (fy²·fxx - 2·fx·fy·fxy + fx²·fyy)
```

**Tangential (нормальное сечение):**

```
κt = (fy²·fxx - 2·fx·fy·fxy + fx²·fyy) / (-S²·sqrt(1+S²))
```

**Streamline:** `κs = -S⁻³·(fx·fy·(fxx-fyy) + (fy²-fx²)·fxy)`.

**Zevenbergen–Thorne коэффициенты (3×3, шаг L), для кросс-проверки:**

```
G = (-Z4+Z6)/(2L);  H = (Z8-Z2)/(2L)
D = ((Z4+Z6)/2 - Z5)/L²;  E = ((Z2+Z8)/2 - Z5)/L²;  F = (-Z1+Z3+Z7-Z9)/(4L²)
→ p=G, q=H, r=fxx=2D, t=fyy=2E, s=fxy=F
Kprofile  = -2·(D·G²+E·H²+F·G·H)/(G²+H²)
Kplan     =  2·(D·H²+E·G²-F·G·H)/(G²+H²)
```

Растровый стенсил — **не для чарта**; приведён, т.к. κ-определения обычно
цитируют через p,q,r,s,t. На TIN p,q,r,s,t берут из per-face градиентов +
локальной квадратичной подгонки по 1-кольцу.

**Per-face градиент линейного поля (workhorse):**

```
∇f|_T = (1/(2A_T)) · Σ_i f_i · (N × e_i)
```

где `N` — единичная нормаль грани, `e_i` — противоположное ребро, `2A_T =
orient2d(i,j,k)` (точный целочисленный).

**Cotangent mean-curvature-normal (Meyer 2003, eq.8):**

```
K(x_i) = (1/(2·A_Mixed)) · Σ_{j∈N1(i)} (cot α_ij + cot β_ij)·(x_i - x_j)
κH = ½·|K(x_i)|;  n = K/|K|
```

cot-вес восходит к Duffin 1959 / Pinkall–Polthier 1993 (public-domain
математика).

**A_Mixed (Meyer 2003):** неострый треугольник →
`(1/8)·(|PR|²·cot∠Q + |PQ|²·cot∠R)`; острый в P → `+area(T)/2`; острый в др.
вершине → `+area(T)/4`.

**Gaussian через angle deficit (Gauss–Bonnet):**
`κG(x_i) = (2π - Σ θ_j) / A_Mixed`.

**Principal из κH, κG:** `Δ = sqrt(max(κH²-κG, 0))`, `κ1=κH+Δ`, `κ2=κH-Δ`
(только величины, без направлений).

**Second fundamental form (Rusinkiewicz 2004)** — для знаковых principal
curvatures **с направлениями**: для каждой грани решить МНК на `II=[[e,f],[f,g]]`
из 3 рёберных уравнений
`II·(e_edge·u, e_edge·v)ᵀ = ((n_b-n_a)·u, (n_b-n_a)·v)ᵀ`, повернуть per-face II в
общий per-vertex tangent frame, накопить с Вороной-весами, диагонализовать 2×2.

**Ridge/valley extremality (Ohtake–Belyaev–Seidel 2004):**
Ridge: `∂κmax/∂(emax)=0`, `∂²κmax/∂(emax)²<0`, `κmax>0`. Valley симметрично с
`κmin<0`. Реализуется нулевыми пересечениями extremality-коэффициента вдоль
рёбер меша, затем связыванием в полилинии.

### 3.3. Алгоритм (TIN): profile/plan/tangential через TIN-операторы

1. Per-face градиент `∇f|_T` (2A_T из точного orient2d → знаменатель точен).
2. Vertex-градиент (p,q): площадь-взвешенное среднее per-face градиентов по
   1-кольцу (детерминированный порядок half-edge).
3. Вторые производные (r,s,t): локальная МНК-квадрика
   `z = ax²+by²+cxy+dx+ey+g` по 1-кольцу (или 2-кольцу при вырождении), `r=2a,
   t=2b, s=c`. Альтернатива — повторное дифференцирование per-face градиентного
   поля.
4. Подставить в κp, κc, κt; `S = sqrt(p²+q²)`.
5. Классификация: **κc<0 → долина/канал, κc>0 → гребень/банка**; κp кодирует
   перелом склона (toe/shoulder).
6. Confidence: понижать на тонких/острых гранях, при высоком остатке квадрики,
   у constrained-рёбер (densified, не исходные данные), при S→0 (κc,κt
   взрываются).

Сложность O(V).

### 3.4. Алгоритм (TIN): principal curvatures + направления (Rusinkiewicz)

1. Единичная нормаль на грань (cross product).
2. Единичная vertex-нормаль (площадь/угол-взвешенное среднее по 1-кольцу).
3. Per-face tangent frame (u,v); МНК-система на II из разностей vertex-нормалей.
4. Повернуть в per-vertex frame, накопить с mixed-Voronoi-весами.
5. Диагонализовать 2×2: `κ1,κ2` (знаковые), `e1,e2`.
6. `κH=(κ1+κ2)/2`, `κG=κ1·κ2`; кросс-проверить κG против angle-deficit.

Сложность O(V), 2×2 eigensolve замкнут.

### 3.5. Алгоритм (TIN): извлечение линий гребней/долин

1. Знаковые κmax,κmin + направления (Rusinkiewicz) ИЛИ κc (геоморфометрический).
2. Геоморфометрический путь: пометить долины κc<0 / гребни κc>0, порог по |κc| и
   по slope (отсечь плоский шум); связать соседние помеченные вершины вдоль
   half-edge в полилинии; проредить до ширины 1.
3. Extremum-путь (OBS): вдоль каждого ребра оценить extremality-коэффициент;
   смена знака с κmax>0 → пересечение гребня; симметрично долина; связать
   пересечения через грани.
4. Опционально Peucker–Douglas: классифицировать pits/peaks/saddles из знакового
   паттерна 1-кольца для seed/топологического порядка сети.
5. Фильтр по длине/силе; не пересекать constrained-ребро вопреки bracketed-глубинам.
6. Confidence: ниже на шумной кривизне (тонкие/острые грани, разреженность).

### 3.6. Публичные источники

- **Zevenbergen, L.W. & Thorne, C.R. (1987).** (см. 2.6). (verified)
- **Evans, I.S. (1980).** An integrated system of terrain analysis and slope
  mapping. *Zeitschrift für Geomorphologie*, Suppl.-Bd. 36, 274–295. (verified —
  open PDF 1980 г. отсутствует; цитировать по печатному изданию.)
- **Peckham, S.D. (2011).** Profile, Plan and Streamline Curvature: A Simple
  Derivation and Applications. *Geomorphometry 2011*, Redlands, CA, 27–30.
  rivix.com/download/Docs/Peckham_2011_Curvature_Final.pdf. (verified)
- **Meyer, M., Desbrun, M., Schröder, P. & Barr, A.H. (2003).** Discrete
  Differential-Geometry Operators for Triangulated 2-Manifolds. В Hege &
  Polthier (eds.), *Visualization and Mathematics III*, Springer, 35–57.
  DOI:10.1007/978-3-662-05105-4_2; PDF multires.caltech.edu/pubs/diffGeoOps.pdf.
  (verified — иногда датируют VisMath'02/2002, расхождение редакционное.)
- **Rusinkiewicz, S. (2004).** Estimating Curvatures and Their Derivatives on
  Triangle Meshes. *Proc. 3DPVT 2004*, 486–493. IEEE.
  DOI:10.1109/TDPVT.2004.1335277. (verified — перед кодом перечитать §2 на точные
  рёберные уравнения.)
- **Ohtake, Y., Belyaev, A. & Seidel, H.-P. (2004).** Ridge-valley lines on
  meshes via implicit surface fitting. *ACM TOG (SIGGRAPH 2004)*, 23(3), 609–612.
  DOI:10.1145/1015706.1015768. (verified)
- **Peucker, T.K. & Douglas, D.H. (1975).** Detection of surface-specific points
  by local parallel processing of discrete terrain elevation data. *Computer
  Graphics and Image Processing*, 4(4), 375–387. DOI:10.1016/0146-664X(75)90005-2.
  (verified)
- **Botsch, M., Kobbelt, L., Pauly, M., Alliez, P. & Lévy, B. (2010).** Polygon
  Mesh Processing. A K Peters/CRC Press. ISBN:978-1568814261. (verified)
- **Pinkall, U. & Polthier, K. (1993).** Computing discrete minimal surfaces and
  their conjugates. *Experimental Mathematics*, 2(1), 15–36.
  DOI:10.1080/10586458.1993.10504266. (verified — provenance cot-Лапласиана; исток
  cot-веса — Duffin 1959.)

> **Стоп-флаг (clean-room):** источник «Crane et al. 2016» для явной формулы
> per-face градиента при верификации **отклонён** (склейка двух разных работ с
> неверными авторами/годом/URL). Сам метод (per-face gradient через нормаль грани
> и повёрнутые рёбра) — публичный и patent-free, но как библиографию использовать
> корректные записи: **de Goes, Crane, Desbrun, Schröder (2013)** «Digital
> Geometry Processing with Discrete Exterior Calculus», SIGGRAPH 2013 Course
> Notes; **de Goes, Desbrun, Tong (2016)** «Vector Field Processing on Triangle
> Meshes», SIGGRAPH 2016, DOI:10.1145/2897826.2927303; n-мерная cot-формула —
> **Crane (2019)**, cs.cmu.edu/~kmcrane/Projects/Other/nDCotanFormula.pdf. Перед
> внесением в `GLOSSARY.md` использовать именно эти, не «Crane et al. 2016».

### 3.7. Clean-room заметка

Определения кривизны — учебниковая диф. геометрия, формализованная для рельефа
Evans (1980) / ZT (1987), переоформленная Peckham (2011). Дискретные операторы
(per-face градиент, cot-Лапласиан, angle-deficit Gaussian, principal curvatures)
— фундамент DDG; cot-формула восходит к Duffin (1959) и Pinkall–Polthier (1993),
public domain. Ridge/valley: Peucker–Douglas (1975) — 50-летний публичный
алгоритм; OBS (2004) — опубликованный SIGGRAPH-метод. Реализовывать **только** из
этих формул; конкретные веса/эвристики без источника → STOP.

### 3.8. Подводные камни

- Кривизна — 2-й порядок, гораздо шумнее наклона. На разреженном/densified TIN
  оценка не лучше качества локальных треугольников → отражать в confidence.
- Острые треугольники портят A_Mixed (барицентрический fallback). Rusinkiewicz
  устойчивее cot-маршрута для principal curvatures на нерегулярном меше.
- κc, κt имеют S в знаменателе (S⁻³…) → взрыв при S→0 (плоское, pit/peak/saddle).
  Slope-floor + низкая confidence; **не** докладывать ridge/valley там.
- Знаковые конвенции (ZT H-знак, «concave negative», ArcGIS ×100) расходятся.
  Валидировать знаки на аналитическом параболоиде до доверия меткам долина/гребень.
- **Не** допускать cot/углы в геометрические предикаты — orient2d/inCircle
  остаются точными целыми; кривизна — float ПОСЛЕ фиксации CDT.
- Profile ≠ plan ≠ tangential: profile — вдоль склона (toe/shoulder), plan/tang —
  поперёк (каналы/банки). Для морских каналов/банок дискриминатор — across-slope.
- Peucker–Douglas raster-native; брать только знаковую логику на 1-кольце,
  сеть упорядочивать через DCEL, не scanline.
- Линии из экстремумов кривизны фрагментарны; нужен порог + связывание +
  утоньшение.
- Vertex-нормали для Rusinkiewicz считать консистентно и детерминированно
  (фикс. half-edge порядок), иначе биас тензора и потеря byte-identical.

---

## 4. Направление стока: D8 / D-infinity / steepest-descent по TIN

### 4.1. Определения

- **Flow direction** — куда стекает вода из ячейки/точки/грани; основа upslope
  area, дренажной сети, тальвегов.
- **SFD** (single-flow) — весь сток в одно направление (D8, steepest-descent по
  грани). **MFD** (multiple-flow) — дробление (Quinn/Freeman/Holmgren);
  D-infinity — дробление максимум между двумя.
- **Steepest descent / антиградиент** — направление макс. падения; на плоской
  грани TIN это `-grad(z)`, единственный вектор на всю грань.
- **Surface model vs network model (Driemel et al. 2012):** surface — вода течёт
  через внутренность треугольников (истинный steepest descent); network — только
  по рёбрам к нижайшему соседу-вершине. Для честной геоморфологии нужен surface.
- **Pit / flat / saddle** — локальный минимум / плоскость / седло; артефакты,
  требующие предобработки.
- **Grid bias** — искажение направлений из-за привязки к сетке (избегают
  D-infinity и TIN-методы).

### 4.2. Формулы

**D8 (O'Callaghan & Mark 1984):**
`dir = argmax_{k∈N8} ((z0 - zk)/L_k)`, `L_k=1` орто, `√2` диаг.; назначается если
`(z0-zk)>0`.

**Per-facet slope vector (Tarboton 1997, eq.1–3) — ядро для TIN:**

```
s1 = (e0 - e1)/d1;  s2 = (e1 - e2)/d2;  r = atan2(s2, s1);  s = sqrt(s1²+s2²)
```

`e0,e1,e2` — высоты трёх вершин фасета; `d1,d2` — катеты. На TIN фасет = реальная
грань, `(s1,s2)` — компоненты антиградиента в локальной системе.

**Edge-clamp (eq.4–6):** если `r<0`: `r=0, s=s1`; если `r>atan(d2/d1)`:
`r=atan(d2/d1), s=(e0-e2)/sqrt(d1²+d2²)`. Аналог TIN-перехода «сток вдоль ребра».

**Global angle:** `rg = af·r' + ac·(π/2)` (af, ac из Table 1; выбран фасет с
max s; ничьи — первый по порядку).

**D-infinity proportioning:** `f1 = α2/(α1+α2)`, `f2 = α1/(α1+α2)` — доли двум
охватывающим соседям (никогда >2).

**Gradient of a triangle plane (общая грань TIN):**

```
n = (P2-P1) × (P3-P1) = (nx,ny,nz)
steepest-descent (в плане) = -(nx,ny)/nz
slope = sqrt(nx²+ny²)/|nz|;  aspect = atan2(-ny, -nx)
```

Per-face версия для нерегулярного TIN, где катеты Тарботона не применимы.

**MFD (Freeman 1991 / Holmgren 1994):**

```
fi = max(0, tan β_i)^p / Σ_j max(0, tan β_j)^p
```

`p`: Freeman ≈1.1, Holmgren ∈[4,6], Quinn = 1; `p→∞` → D8.

### 4.3. Алгоритм (TIN, целевой): surface steepest-descent по граням

1. Per-face антиградиент `-(nx,ny)/nz` (константа на грани).
2. Из точки/грани вести trickle path до пересечения с ребром.
3. Через общее ребро (half-edge twin) перейти в соседнюю грань, продолжить.
4. В вершине/седле: определить грань-преемник или расщепить сток (седло → две
   долины).
5. До локального минимума или границы террейна.
6. Для дренажа: обрабатывать треугольники в порядке приоритета по высоте
   (топологический порядок), накапливая сток (Yu/van Kreveld/Snoeyink 1996).

Знаки компонент антиградиента и сторона выхода через ребро проверяются точным
orient2d. Сложность: путь Θ(n); речная сеть до Θ(n²) в худшем случае; запрос
«течёт ли из p в q» в surface model **NP-труден** (Driemel et al.) — не строить
наивно глобальные водосборы перебором.

### 4.4. Публичные источники

- **O'Callaghan, J.F. & Mark, D.M. (1984).** The extraction of drainage networks
  from digital elevation data. *CVGIP*, 28(3), 323–344.
  DOI:10.1016/S0734-189X(84)80011-0. (verified)
- **Tarboton, D.G. (1997).** A new method for the determination of flow
  directions and upslope areas in grid DEMs. *Water Resources Research*, 33(2),
  309–319. DOI:10.1029/96WR03137. (verified)
- **Quinn, P.F., Beven, K.J., Chevallier, P. & Planchon, O. (1991).** The
  prediction of hillslope flow paths… *Hydrological Processes*, 5(1), 59–79.
  DOI:10.1002/hyp.3360050106. (verified)
- **Freeman, T.G. (1991).** Calculating catchment area with divergent flow…
  *Computers & Geosciences*, 17(3), 413–422. DOI:10.1016/0098-3004(91)90048-I.
  (verified)
- **Holmgren, P. (1994).** Multiple flow direction algorithms… *Hydrological
  Processes*, 8(4), 327–334. DOI:10.1002/hyp.3360080405. (verified)
- **Driemel, A., Haverkort, H., Löffler, M. & Silveira, R.I. (2012).** Flow
  Computations on Imprecise Terrains. arXiv:1111.1651 (JoCG 2013). (verified)
- **Yu, S., van Kreveld, M. & Snoeyink, J. (1996).** Drainage queries in TINs.
  *Proc. SDH'96*, Delft. (verified, серая литература)
- **Jones, N.L., Wright, S.G. & Maidment, D.R. (1990).** Watershed delineation
  with triangle-based terrain models. *J. Hydraulic Engineering*, 116(10),
  1232–1251. DOI:10.1061/(ASCE)0733-9429(1990)116:10(1232). (verified)
- **Theobald, D.M. & Goodchild, M.F. (1990).** Artifacts of TIN-based surface
  flow modeling. *Proc. GIS/LIS'90*, 955–964. (verified, серая литература)
- **de Berg, M., Haverkort, H. & Tsirogiannis, C. (2011).** Implicit Flow
  Routing on Terrains… *SODA'11*, 285–296. (verified — год **2011**, не 2009;
  третий автор Tsirogiannis.)
- **De Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis —
  Gradient, slope and aspect. (verified — первый автор «De Smith».)
- **RichDEM** Flow Metrics docs (формулы Freeman/Holmgren/Quinn).
  richdem.readthedocs.io/en/latest/flow_metrics.html. (verified, вторичный.)

### 4.5. Clean-room заметка

Все четыре метода — стандартные публичные, патентов на сами алгоритмы не
обнаружено. **КРИТИЧНО:** реализации **не** public domain — TauDEM под GPLv2,
CGAL под GPLv3; код **не брать**, только опубликованные формулы (Tarboton eq.1–6;
gradient-of-plane; Freeman/Holmgren partition). Per-face градиент и переход через
ребро — общие результаты векторного анализа и computational geometry. Если
понадобится **строить точки выхода** trickle path на рёбрах — это конструирование
точек, выходит за рамки v1 (BRIEF §8): **СТОП и согласование**.

### 4.6. Подводные камни

- Растровые D8/D-inf/MFD — окно 3×3 = ресемплинг чарта, **запрещено**. Брать
  только формулу уклона грани.
- Pits/flats на TIN многочисленны (Theobald & Goodchild) → стратегия предобработки
  (см. раздел 6, spilling saddles вместо растрового filling).
- Surface model NP-труден для «течёт из p в q» → топологический порядок по высоте.
- Седла расщепляют сток; наивный single-successor теряет ветвь.
- D8 — grid bias и дискретность 45° → не основной метод; baseline / разрешение flats.
- Почти вертикальные грани (стенка причала): малый nz → большой уклон, численно
  опасно; стенки — constrained edges, сток через них, вероятно, барьер — решить
  семантику явно.
- Edge-clamp (eq.4–6) **не пропускать** — иначе несогласованный переход.
- MFD-показатель p — свободный параметр; зафиксировать и задокументировать
  (детерминизм).
- Ничьи разрешать детерминированно (первый по порядку фасетов) → byte-identical.

---

## 5. Накопление стока / водосборная площадь / порог инициации русла

### 5.1. Определения

- **Flow accumulation** — суммарная upslope-площадь (опц. взвешенная нагрузкой
  r), дренирующая через элемент; r=1 → contributing area.
- **Specific catchment area (SCA), a = A/b** — contributing area на единицу
  ширины контура; убирает зависимость от разрешения; вход геоморфических порогов и
  TWI.
- **Channel head / initiation** — верхняя точка различимого русла.
- **Support-area threshold A_t** — мин. contributing area для объявления «русло».
- **Slope-area threshold** — `A·S^θ ≥ C`; форма Montgomery–Dietrich `(A/b)·S² = const`.
- **Topological order** — каждый upslope-элемент обработан до того, в который он
  дренирует (Kahn / indegree-0).
- **Constant stream drop (Broscoe 1959)** — средний дроп вдоль рек данного порядка
  ~ независим от порядка; объективный тест порога (Tarboton et al. 1991).

### 5.2. Формулы

**Conservation:** `Σ_j P_ij = 1`, `0 ≤ P_ij ≤ 1` (Tarboton & Baker 2008, eq.1).

**Master recursion (element-agnostic; eq.3):**

```
A_i = r_i · Δ + Σ_{k: P_ki>0} P_ki · A_k
```

Δ — площадь элемента (для грани TIN — площадь треугольника); явно заявлено
применимым к **grid, TIN и contour-flow-tube** (verbatim из Tarboton & Baker
2008). Завершается ⇔ поле ацикличное.

**SCA:** `a = A/b`; на TIN `b` — длина out-flow shared-edge.

**D-infinity split:** `P_1=(α2-r)/(α2-α1)`, `P_2=(r-α1)/(α2-α1)`.

**Montgomery–Dietrich (1992, verbatim):**

```
(A/b)·S² = C,  C ∈ [25 м, 200 м]
  eq.(6): (A/b)S² = 25 м  (нижняя граница)
  eq.(5): (A/b)S² = 200 м (верхняя граница)
```

Channel heads в полосе 25 < (A/b)S² < 200 м. (Размерные формы: AS²=4000 м² и
AS²=500 м².)

**Обобщённый slope-area:** `A·S^θ ≥ C`, θ ≈ 1..2 (Montgomery–Dietrich 1988).

**Per-face steepest-descent (TIN):** см. раздел 4; `2A_T = orient2d` точный.
Для leadline: глубины вместо высот, downslope = глубже.

### 5.3. Алгоритм (TIN): топологическое накопление + FFN

1. Построить flow-DAG: узлы = грани TIN; направленное ребро k→i с весом P_ki при
   спилле через shared half-edge. DCEL twin/next → O(1) адъяцентность.
2. Проверить ацикличность; back-edge = закрытая депрессия → флаг sink + низкая
   confidence, **не** растровый fill.
3. Инициализировать `A_i = r_i·Δ_i`.
4. Kahn (indegree-0 peeling): эмитить грани с indegree 0, декрементировать
   преемников; confluence эмитится **только** после всех контрибьюторов.
5. Sweep: добавлять `P_ki·A_k` в каждую downslope-грань.
6. SCA `a_i = A_i/b_i` (out-edge length); slope `S_i` из per-face градиента.

**Facet-Flow Network (Rheinwalt et al. 2019)** — опубликованный TIN-native аналог:
per-facet gradient + SCA через shared edges + BFS/топологическое накопление, где
confluence-фасеты ждут всех вкладов. Цитировать как публичную основу «flow
accumulation on a TIN».

Сложность O(V+E) sweep; O(N log N) топосорт.

**Constant-stream-drop порог (Tarboton, Bras & Rodriguez-Iturbe 1991):** для
кандидата A_t извлечь сеть, посчитать Strahler-порядки и дропы, t-тест среднего
дропа 1-го порядка против высших; уменьшать A_t до первого |t|>2; взять
наименьший A_t с |t|<2.

### 5.4. Публичные источники

- **O'Callaghan & Mark (1984).** (см. 4.4). (verified)
- **Tarboton, D.G. (1997).** (см. 4.4). (verified)
- **Tarboton, D.G. & Baker, M.E. (2008).** Towards an Algebra for Terrain-Based
  Flow Analysis. Ch.12 в *Representing, Modeling and Visualizing the Natural
  Environment* (Innovations in GIS **13**), CRC Press. DOI:10.1201/9781420055504;
  full text hydrology.usu.edu/dtarb/TarbotonBakerFinal.pdf. (verified — eq.1, eq.3
  и применимость к grid/TIN/contour прочитаны verbatim.)
- **Rheinwalt, A., Goswami, B. & Bookhagen, B. (2019).** A Network-Based Flow
  Accumulation Algorithm for Point Clouds: Facet-Flow Networks (FFNs). *JGR: Earth
  Surface*, 124, 2013–2033. DOI:10.1029/2018JF004827; code
  github.com/Rheinwalt/FacetFlowNetwork. (verified — выпуск иногда индексируют как
  124(7).)
- **Moore, I.D., Grayson, R.B. & Ladson, A.R. (1991).** Digital terrain
  modelling… *Hydrological Processes*, 5(1), 3–30. DOI:10.1002/hyp.3360050103.
  (verified — определение SCA a=A/b.)
- **Montgomery, D.R. & Dietrich, W.E. (1988).** Where do channels begin?
  *Nature*, 336(6196), 232–234. DOI:10.1038/336232a0. (verified)
- **Montgomery, D.R. & Dietrich, W.E. (1992).** Channel Initiation and the
  Problem of Landscape Scale. *Science*, 255(5046), 826–830.
  DOI:10.1126/science.255.5046.826. (verified — eq.5/6 прочитаны verbatim.)
- **Tarboton, D.G., Bras, R.L. & Rodriguez-Iturbe, I. (1991).** On the extraction
  of channel networks from digital elevation data. *Hydrological Processes*, 5(1),
  81–100. DOI:10.1002/hyp.3360050107. (verified)
- **Mark, D.M. (1988).** Network models in geomorphology. В Anderson (ed.),
  *Modelling Geomorphological Systems*, Wiley, 73–97. (verified — атрибуция через
  Tarboton & Baker 2008.)
- **TauDEM 5** docs — D-Infinity Contributing Area.
  hydrology.usu.edu/taudem/taudem5/help53/DInfinityContributingArea.html.
  (verified, вторичный; код **не** копировать — GPL.)

### 5.5. Clean-room заметка

Все методы — учебниковая публичная гидрология с рецензируемыми источниками,
десятилетиями в open-source (TauDEM, GRASS r.watershed, SAGA, RichDEM). TIN-native
реализация (per-facet gradient + shared-edge SCA + топологическое накопление)
опубликована как FFN (Rheinwalt 2019, MIT-style код) и как element-agnostic
рекурсия для TIN в Tarboton & Baker (2008). **Стоп-флаг:** точные веса
multi-edge split внутри FFN были за пейволлом и **не** прочитаны verbatim — перед
кодом multi-downslope-edge split: либо достать полный текст Rheinwalt 2019, либо
спроектировать split из первых принципов (проекция steepest-descent вектора на
выходные рёбра, вес по длине ребра) и **цитировать эту конструкцию**, не выдавать
за формулу из статьи. Код TauDEM/RichDEM/SAGA не копировать.

### 5.6. Подводные камни

- **Никакого растра** ради «заимствования» D8/D-inf — per-face gradient +
  half-edge.
- Ацикличность — условие корректности, не деталь; на дне реальны закрытые
  депрессии (scour pits, basins) → флаг sink + confidence, **не** fill.
- Flat/near-zero-gradient грани — ill-defined direction, где double флипает знак →
  EXACT orient2d; для истинно плоских — детерминированный tie-break, не epsilon.
- Confluence должна ждать ВСЕ вклады (топопорядок) — иначе тихое занижение SCA.
- Contour width b непостоянна на TIN — определить консистентно (out-flow
  shared-edge length), иначе SCA несравнимы между гранями.
- Пороговые константы environment-specific (25–200 м — для soil-mantled
  Oregon/California; θ варьирует ~1..2). Экспонировать θ, C как параметры +
  confidence-note у near-threshold.
- SCA (a=A/b), не сырая площадь — иначе resolution-dependent неверные channel heads.
- Tie-break топоочереди и равных уклонов — фикс. индекс, не hash-order.

---

## 6. Тальвеги / линии долин / русловая сеть; drainage enforcement (ANUDEM)

> Объединяю две тесно связанные темы: извлечение тальвегов/гребней и обеспечение
> стока (drainage enforcement / carving). На морском дне терминология инвертируется:
> «долина/тальвег» = канал/жёлоб (локальные минимумы глубины при конвергентной
> плановой кривизне), «гребень» = банка/вал.

### 6.1. Определения

- **Тальвег** — линия по самой низкой части долины/канала; математически слоуплайн
  в зоне конвергенции (κc<0); физически — линия концентрации воды/наносов.
- **Гребень** — слоуплайн в зоне дивергенции (κc>0); тальвеги и гребни —
  взаимосвязанные деревья (Werner 1988).
- **Слоуплайн / линия наибольшего ската** — всюду ⊥ горизонталям (Cayley 1859).
- **Критические точки (Морс):** pit (минимум), pass/saddle (седло), peak
  (максимум). Course lines (седло↔пит) = тальвеги; ridge lines (седло↔пик) =
  гребни (Cayley/Maxwell).
- **Surface network / граф Пфальца** — вершины pit/pass/peak, рёбра каналы/гребни.
- **Spilling saddle** — седло, через которое эндорейный бассейн переливается в
  соседний; соединяет депрессии БЕЗ правки рельефа.
- **Spurious pit** — локальный минимум-артефакт разреженных данных, не реальный
  бассейн.
- **Descending chain / breach channel / carving** — путь, принудительно монотонно
  нисходящий от sink к нижнему outlet; filling поднимает интерьер, breaching/carving
  опускает узкий канал.
- **Constrained edge (CDT)** — сегмент, форсированный как ребро триангуляции;
  leadline помечает carved-тальвеги как constrained, immutable break-edges.

### 6.2. Формулы

**Plan curvature как критерий тальвега** (см. раздел 3): κc<0 → конвергентно →
долина. (Знаковую конвенцию проверять на аналитическом канале.)

**Площадь водосбора + порог:** `A(c) = area(c) + Σ_{upstream} A(u)`;
тальвег = `{c : A(c) ≥ A_threshold}` (см. раздел 5).

**Transversal deviation (D8-LTD)** — недисперсная трассировка: выбрать соседа,
минимизирующего НАКОПЛЕННОЕ вдоль пути поперечное отклонение `Σ|TD_i|` от
истинного направления ската. Доказано сходится к точному слоуплайну при ds→0
(Orlandini 2014). **Ключ к гладкому тальвегу без зубцов.**

**Критерий значимости (pruning):** keep thalweg if `drainage_area ≥ A_c`; keep
ridge if `dispersal_area ≥ S_c` (Moretti & Orlandini 2023). Даёт и уровень
детализации, и меру confidence.

**Pit-тест на TIN:** `isPit(v) = ∀ u∈1-ring(v): z[u] > z[v]` (строго; равенство →
flat, отдельно).

**Saddle-тест (alternation count):** упорядочить 1-кольцо циклически,
`sign_i = sign(z[u_i]-z[v])`; `flips` = число смен знака; `isSaddle(v) =
(flips ≥ 4)`. (Минимум=0 all-up, максимум=0 all-down, regular=2, saddle≥4 —
дискретно-морсовский критерий Банкоффа.)

**ANUDEM descending-chain (tolerance-bounded):** для sink s найти lowest saddle к
нижнему outlet o; форсировать монотонный спуск s→saddle→o, опуская узел не более
чем на Tolerance: `z'[node] = max(z_target[node], z_orig[node] - Tolerance)`;
если монотонность требует противоречить данным сверх Tolerance — **пропустить**.
В leadline исходные узлы имеют **нулевой** tolerance (не двигаются), опускаются
только вставленные тальвег-вершины, и carved-глубина остаётся в DEPARE-bracket
(тальвег 12 м между контурами 10 и 15 м остаётся в [10,15]).

**Lindsay least-cost breach cost:** `Σ_path max(0, requiredZ_monotone - Z_cell)`;
путь минимизирует это (priority-flood с back-link). На TIN — вершины/рёбра вдоль
half-edge пути; constrained mode ограничивает max breach depth/length.

> Priority-Flood с epsilon (fill-вариант) приведён для справки; **filling в
> leadline неуместен** — он поднимает глубину (мельчает дно), анти-консервативно
> для advisory-батиметрии. Дефолт — carving/breaching.

### 6.3. Алгоритм (TIN): извлечение тальвег/гребень (LANDMARK-вдохновлённый)

1. Найти критические точки (pit/saddle/peak) обходом 1-кольца half-edge
   (alternation count).
2. Из каждого седла выпустить две линии наискорейшего спуска (сегменты тальвега к
   питам) и две линии наискорейшего подъёма (гребни к пикам).
3. Слоуплайны трассировать по граням TIN (D8-LTD-аналог на гранях, недисперсно).
4. Эндорейные бассейны соединять через **spilling saddles** вместо растрового
   depression-filling — рельеф не меняется.
5. Прорезать (prune) по A_c (тальвеги) / S_c (гребни).
6. Тальвеги/гребни ложатся как breaklines/constrained edges в TIN; confidence из
   drainage area / rejunction length.

### 6.4. Алгоритм (TIN): drainage enforcement (ANUDEM-style carving) — рекомендуемый

1. CDT с исходными узлами и constrained immutable рёбрами (предикаты точные,
   __int128).
2. Critical-point pass: классификация pit/saddle/regular/peak (alternation count,
   CCW порядок half-edge).
3. Фильтр pits: spurious, если не declared real basin.
4. Для каждого spurious pit s искать обходом half-edge lowest saddle на ободе
   водосбора, ведущий к строго нижней вершине/outlet/границе (поиск по
   критическим точкам + monotone front, как ANUDEM).
5. Построить descending chain s→saddle→outlet; **вставить новые Steiner-вершины
   строго внутри граней или на constrained-рёбра**; исходные не двигать.
6. Опустить цепочку к монотонному профилю, ограничив Tolerance и DEPARE-bracket;
   если требуется противоречить данным сверх tolerance — пропустить (оставить pit)
   + низкая confidence.
7. Пометить carved-тальвег как constrained break-edges (re-триангуляция не
   флипает их).
8. Re-валидация: pit-pass снова; assert spurious-pit count ↓ и bracket держится;
   эмитить confidence (низкую вдоль синтетических тальвегов).

Сложность ~O(P·log V) с очередью по сёдлам, P=#pits.

**Breaching/carving fallback (Soille 2003 / Lindsay 2016 hybrid):** priority-flood
очередь по вершинам с ключом (z, vertex-index) + back-link half-edge; от
spurious pit трассировать back-links вниз; carve монотонным профилем; selective/
constrained mode при превышении порогов глубины/длины — **не** fill.

**Flat-edge rectification (Garbrecht–Martz 1997, портировано):** обнаружить
flat-конфигурации (V-shape flat edges, sink nodes; Zhang et al. 2018); назначить
градиент «прочь от высокого + к низкому outlet» вставкой interior Steiner-вершин с
бесконечно-малой градированной глубиной (ниже Tolerance); соединить в descending
chain.

### 6.5. Публичные источники

**Тальвеги / surface networks:**

- **Cayley, A. (1859).** On Contour and Slope Lines. *Phil. Mag.*, 18(120),
  264–268. DOI:10.1080/14786445908642760. (verified)
- **Maxwell, J.C. (1870).** On Hills and Dales. *Phil. Mag.*, 40(269), 421–427.
  DOI:10.1080/14786447008640422. (verified)
- **Pfaltz, J.L. (1976).** Surface Networks. *Geographical Analysis*, 8(1),
  77–93. DOI:10.1111/j.1538-4632.1976.tb00530.x. (verified)
- **Werner, C. (1988).** Formal analysis of ridge and channel patterns…
  *Annals AAG*, 78(2), 253–270. DOI:**10.1111/j.1467-8306.1988.tb00206.x**
  (исправленный суффикс DOI; исходный …tb00205.x неверен). (verified)
- **Peucker & Douglas (1975).** (см. 3.6). (verified)
- **Tarboton (1997); O'Callaghan & Mark (1984); Orlandini et al. (2003);
  Orlandini & Moretti (2014).** D8-LTD / D-infinity (см. 4.4 и ниже). (verified)
- **Orlandini, S., Moretti, G., Franchini, M., Aldighieri, B. & Testa, B.
  (2003).** Path-based methods for nondispersive drainage directions… *WRR*,
  39(6), 1144. DOI:10.1029/2002WR001639. (verified)
- **Orlandini, S. & Moretti, G. (2014).** Analytical basis for determining slope
  lines in grid DEMs. *WRR*, 50(1), 526–539. DOI:10.1002/2013WR014606. (verified)
- **Moretti, G. & Orlandini, S. (2023).** Thalweg and Ridge Network Extraction
  From Unaltered Topographic Data… *JGR: Earth Surface*, 128, e2022JF006943.
  DOI:10.1029/2022JF006943 (CC-BY). (verified — но фирменные термины «LANDMARK» и
  «average rejunction length» и точное определение тальвега **не** подтверждены
  verbatim (paywall); сверить по open-access PDF на idrologia.unimore.it перед
  цитированием этих терминов.)
- **Lindsay, J.B. & Seibert, J. (2012/2013).** Measuring the significance of a
  divide… *IJGIS*, 27(7), 1453–1468. DOI:10.1080/13658816.2012.705289. (verified)
- **Montgomery & Dietrich (1989).** Source areas, drainage density, and channel
  initiation. *WRR*, 25(8), 1907–1918. DOI:10.1029/WR025i008p01907. (verified)
- **Pike, Evans & Hengl (2009).** (см. 2.6). (verified)
- **Hormann, K. (1969).** Geomorphologische Kartenanalyse… *Z. Geomorph.*, 13,
  75–98. (**uncertain** — нем. оригинал без доступного текста; содержание
  подтверждено только вторично через Pike/Evans/Hengl 2009. Karl Hormann, не Kai
  Hormann.)
- **Pelletier, J.D. (2013).** A robust, two-parameter method for drainage networks…
  *WRR*, 49(1), 75–89. DOI:10.1029/2012WR012452. (verified)
- **Hooshyar, M. et al. (2016).** Valley and channel networks extraction based on
  local topographic curvature… *WRR*, 52(10), 8081–8102. DOI:10.1002/2015WR018479.
  (verified)

> **Уточнение атрибуции (clean-room):** ZT (1987) корректно атрибутировать
> **profile**-кривизну; **tangential/planform**-кривизну (с нормалью к
> поверхности) формализовали позже — **Krcho (1991)** / **Mitášová & Hofierka
> (1993)**, *Mathematical Geology*. Критерий «знак плановой/тангенциальной
> кривизны = долина vs гребень» приписывать Krcho/Mitášová–Hofierka, не ZT.

**Drainage enforcement / carving:**

- **Hutchinson, M.F. (1989).** A new procedure for gridding elevation and stream
  line data with automatic removal of spurious pits. *J. Hydrology*, 106(3–4),
  211–232. DOI:10.1016/0022-1694(89)90073-5. (verified)
- **Hutchinson, M.F., Xu, T. & Stein, J.A. (2011).** Recent Progress in the
  ANUDEM Elevation Gridding Procedure. *Geomorphometry 2011*, 19–22.
  geomorphometry.org/uploads/pdf/pdf2011/HutchinsonXu2011geomorphometry.pdf.
  (verified — описание «lowest adjacent saddle / descending chain condition /
  elevation tolerance» прочитано verbatim.)
- **Hutchinson, M.F., Stein, J.A., Stein, J.L. & Xu, T. (2009).** Locally
  adaptive gridding of noisy high resolution topographic data. *18th IMACS/MODSIM
  Congress*, Cairns. mssanz.org.au/modsim09/F13/hutchinson.pdf. (verified — полный
  список авторов 4, не 2.)
- **ESRI.** How Topo to Raster works. (verified — независимое публичное описание
  ANUDEM, Tolerance 1.)
- **Planchon, O. & Darboux, F. (2002).** A fast, simple and versatile algorithm to
  fill the depressions of DEMs. *CATENA*, 46(2–3), 159–176.
  DOI:10.1016/S0341-8162(01)00164-3. (verified — fill-контраст.)
- **Barnes, R., Lehman, C. & Mulla, D. (2014).** Priority-Flood… *Computers &
  Geosciences*, 62, 117–127. DOI:10.1016/j.cageo.2013.04.024. (verified — работает
  и на irregular meshes, может carve.)
- **Soille, P., Vogt, J. & Colombo, R. (2003).** Carving and adaptive drainage
  enforcement of grid DEMs. *WRR*, 39(12), 1366. DOI:10.1029/2002WR001879.
  (verified)
- **Lindsay, J.B. (2016).** Efficient hybrid breaching-filling sink removal…
  *Hydrological Processes*, 30(6), 846–857. DOI:10.1002/hyp.10648. (verified)
- **Garbrecht, J. & Martz, L.W. (1997).** The assignment of drainage direction
  over flat surfaces… *J. Hydrology*, 193(1–4), 204–213.
  DOI:10.1016/S0022-1694(96)03138-1. (verified)
- **Zhang, F., Zhou, Q., Li, Q., Wu, G. & Liu, J. (2018).** An enhanced approach
  for surface flow routing over drainage-constrained TINs. *Transactions in GIS*,
  **22(1), 43–57**. DOI:10.1111/tgis.12294. (verified — **исправленная
  атрибуция**: первый автор Fangli Zhang; «Loáiciga»/«Du» НЕ авторы; том/страницы
  22(1):43–57, не 22(2):471–487. Ближайший опубликованный прецедент TIN drainage
  enforcement.)
- **Wang, L. & Liu, H. (2006).** An efficient method for identifying and filling
  surface depressions… *IJGIS*, 20(2), 193–213. DOI:10.1080/13658810500433453.
  (verified)

### 6.6. Clean-room заметка

Все методы — стандартные публичные с рецензируемыми источниками. ANUDEM
drainage enforcement задокументирован самим автором (Hutchinson 1989; Hutchinson,
Xu & Stein 2011) И независимо в публичной документации ESRI — работать от ЭТИХ
описаний, не от проприетарного ANUDEM-кода. Pit/saddle классификация, per-face
gradient flow (Jones et al. 1990), Priority-Flood (Barnes 2014; Wang & Liu 2006),
Planchon–Darboux, Soille 2003 carving, Lindsay 2016 breaching, Garbrecht–Martz
1997 — стандартны, широко переизложены в open-source (GRASS, WhiteboxTools,
TopoToolbox, RichDEM). Патентов на drainage enforcement / breaching / priority-
flood не найдено; ANUDEM — коммерческий продукт, но МЕТОД опубликован. **Trip-wire:**
каждый шаг carving трассируется к цитате;
шаг без источника — STOP. Если конкретная Steiner-эвристика/confidence-вес без
источника — STOP. Историчные Cayley 1859 / Maxwell 1870 целиком не прочитаны;
содержание подтверждено через Pike/Evans/Hengl 2009.

### 6.7. Подводные камни

- **Направление знака:** дно — глубже = ниже. Filling **поднимает** поверхность
  (мельчает), анти-консервативно → дефолт carving/breaching, не fill. Пинить
  конвенцию в одном месте.
- Не противоречить чарту: исходные узлы — ZERO tolerance; опускать только
  Steiner-вершины, только в DEPARE-bracket; assert bracket.
- Не заполнять реальные бассейны (declared sink list / depth+area threshold).
- Flats — отдельная, более сложная проблема, чем pits (V-shape flat edges, sink
  nodes; Zhang 2018); naive steepest descent зависает → graded Steiner-вставка
  (Garbrecht–Martz) до трассировки.
- Знаковая конвенция кривизны различается между пакетами — проверить на канале.
- Чистый D8 даёт ступенчатый зубчатый тальвег → D8-LTD / непрерывная трассировка
  по aspect грани, не пост-сглаживание.
- Депрессии: растровый depression-filling **запрещён** (правка чарта) →
  spilling-saddle.
- Кривизна (2-я производная) шумна на разреженном TIN → flow/topology-методы
  предпочтительнее плановой кривизны там.
- Порог A_threshold резко меняет густоту — параметр, показать чувствительность в
  gate.
- Сглаживание полилинии может вытолкнуть тальвег за грань/пересечь constrained —
  сглаживать **только новые узлы** и проверять exact orient2d (остался внутри
  грани).
- Седла могут быть вырожденными (monkey saddle, плоские грани, равные высоты) →
  детерминированный tie-break (reproducibility).
- Steiner-explosion: carving + re-триангуляция могут флипнуть Delaunay-рёбра →
  тальвег как constrained, вставки внутрь граней / на constrained (no constructed
  intersections в v1).
- Over-carving («quarry») → ограничить depth/length, fallback к pit + низкая
  confidence.
- Confidence обязательна вдоль carved-цепочек; gate показывает прозрачностью/
  штриховкой.
- Валидировать против held-out DTM (RMSE ↓ vs naive), не против себя.

---

## 7. Анизотропная / направленная интерполяция вдоль склона

### 7.1. Определения

- **Геометрическая анизотропия** — корреляция одинакова после линейного
  преобразования (поворот+масштаб); ранг меняется с направлением, sill — нет.
  Эллипс с главной/минорной осями.
- **Зональная анизотропия** — меняется sill (вложенная структура с ∞ рангом в
  одном направлении).
- **Anisotropy ratio** — `a = range_major/range_minor (≥1)`.
- **Anisotropy angle/azimuth** — ориентация главной оси макс. непрерывности
  (в leadline — вдоль склона/русла).
- **Структурный тензор** — локальная ковариация градиентов 2×2; собств. векторы
  → ориентация, собств. значения → сила направления.
- **LVA** — угол и отношение анизотропии заданы полем по домену.
- **Когерентность** — `c = (λ1-λ2)/(λ1+λ2) ∈ [0,1]`; управляет переходом
  изо↔анизо.
- **Per-face градиент** — постоянный ∇z на грани (P1/барицентрические функции
  формы).

### 7.2. Формулы

**Приведённое анизотропное расстояние:**

```
h' = sqrt((dx·cosφ + dy·sinφ)² + ((-dx·sinφ + dy·cosφ)/a)²)
```

Эквивалентная квадратичная форма: `h'² = hᵀ M h`, `M = Rᵀ·diag(1, 1/a²)·R` —
симметричная положительно-определённая метрика. (Соглашение угла: KRIGE2D
`φ = 90° - θ1`; **фиксировать в `DECISIONS.md`**.)

**Анизотропная вариограмма:** `γ(dx,dy) = γ_iso(h'(dx,dy))` (анизотропию вносить
ТОЛЬКО через расстояние).

**Ординарный кригинг:** `Σ_j λ_j·γ(x_i,x_j) + μ = γ(x_i,x0)` ∀i; `Σ_j λ_j = 1`;
оценка `z*(x0)=Σ λ_j z(x_j)`; дисперсия `σ²_OK` → confidence (раздел 9).

**Анизотропный/направленный IDW:** `z*(x0)=(Σ w_i z_i)/(Σ w_i)`, `w_i = 1/(h'_i)^p`.

**Steering matrix (Takeda 2007):**

```
C_i = γ_i · U(θ_i) · diag(σ_i, 1/σ_i) · U(θ_i)ᵀ
```

θ_i, σ_i, γ_i из SVD локальной матрицы градиентов. Ядро вытягивается ВДОЛЬ
изолинии (⊥ градиенту).

**Steering kernel weight:**
`K(x_i-x0) = (sqrt(det C_i)/(2πh²))·exp(-(x_i-x0)ᵀ C_i (x_i-x0)/(2h²))`.

**Когерентность / переход:** `c=(λ1-λ2)/(λ1+λ2)`, `a(c)=1+(a_max-1)·c`.

**Per-face градиент (P1):** `grad z = Σ_k z_k·grad N_k = const на грани`,
`grad N_k = (1/(2A))·[y_{k+1}-y_{k+2}; x_{k+2}-x_{k+1}]`, `2A=orient2d(v1,v2,v3)`.

**Структурный тензор в вершине (1-ring):**
`S(v) = (Σ_{f∈ring} A_f·g_f g_fᵀ)/(Σ A_f)`, `g_f = grad z|_f`. SVD → θ(v), c(v).

**LVA non-Euclidean distance:** `d_LVA(a,b) = min_P Σ_{(u,v)∈P}
sqrt((v-u)ᵀ M(mid) (v-u))` (Dijkstra по графу TIN); затем MDS/landmark-Isomap →
евклидово вложение (гарантия положительной определённости кригинга).

### 7.3. Алгоритм (TIN): gradient-guided / steering

1. Per-face градиент g_f (барицентрические функции формы).
2. На вершину: площадь-взвешенный структурный тензор S(v) по 1-кольцу half-edge.
3. SVD S(v) → θ(v) (главная ось ⊥ градиенту = вдоль изобаты), λ1,λ2.
4. `c(v)=(λ1-λ2)/(λ1+λ2)`, `a(v)=1+(a_max-1)·c`, steering-матрица C_v.
5. Для новой вершины x0 в грани: веса соседних узлов = steering-ядро с
   барицентрически-интерполированной C; оценка = взвешенное среднее.
6. Confidence ← c(v).

Сложность O(F) на градиенты + O(deg) на вершину; 2×2 SVD замкнут.

### 7.4. Алгоритм (TIN): LVA-кригинг по графу TIN

1. Поле θ(v), a(v) из структурного тензора.
2. Граф TIN (DCEL): вес ребра = анизотропная длина с локальной M.
3. Dijkstra по half-edge → кратчайшие анизотропные расстояния.
4. MDS/landmark-Isomap → q-мерное вложение.
5. Обычный изотропный кригинг в вложенном пространстве; вернуть оценку + дисперсию.

Применять при сильно искривлённом направлении (изогнутое русло).

### 7.5. Публичные источники

- **Isaaks, E.H. & Srivastava, R.M. (1989).** An Introduction to Applied
  Geostatistics. Oxford Univ. Press. ISBN 0-19-505012-6. (verified)
- **Goovaerts, P. (1997).** Geostatistics for Natural Resources Evaluation.
  Oxford Univ. Press. ISBN 0-19-511538-4. (verified)
- **SAS/STAT** — PROC KRIGE2D: Geometric Anisotropy. (verified — матрицы поворота/
  масштаба, приведённое расстояние.)
- **Kim, J. & Deutsch, C.V. (2022).** Calculation and Modeling of Variogram
  Anisotropy. *Geostatistics Lessons*.
  geostatisticslessons.com/lessons/variogramanisotropy. (verified)
- **Ribeiro, P.J. & Diggle, P.J.** geoR — `coords.aniso`.
  rdrr.io/cran/geoR/man/coords.aniso.html. (verified)
- **Takeda, H., Farsiu, S. & Milanfar, P. (2007).** Kernel Regression for Image
  Processing and Reconstruction. *IEEE TIP*, 16(2), 349–366.
  DOI:10.1109/TIP.2006.888330. (verified)
- **Takeda, H. (2010).** *Locally Adaptive Kernel Regression Methods for
  Multi-dimensional Signal Processing* (PhD thesis, UC Santa Cruz, advisor
  Milanfar). (verified — точное название «…Multi-dimensional Signal Processing».)
- **Boisvert, J.B. & Deutsch, C.V. (2011).** Programs for kriging and SGS with
  LVA using non-Euclidean distances. *Computers & Geosciences*, 37(4), 495–510.
  DOI:10.1016/j.cageo.2010.03.021. (verified)
- **Boisvert, J.B., Manchuk, J.G. & Deutsch, C.V. (2009).** Kriging in the
  Presence of LVA Using Non-Euclidean Distances. *Math. Geosciences*, 41(5),
  585–601. DOI:10.1007/s11004-009-9229-1. (verified)
- **CCG** Report 09, paper 103 — Kriging and Simulation with LVA (2007). (verified)
- **Nentchev, A.** PhD thesis (TU Wien), *Numerical Analysis and Simulation in
  Microelectronics by Vector Finite Elements*, §4.1.3 (постоянный градиент P1,
  ур. 4.41). (verified)
- **Guermond, J.-L.** Finite Element Interpolation, lecture notes (Texas A&M,
  M610). (**uncertain** — P1 shape functions = барицентрические подтверждены, но
  явную формулу постоянного градиента в этом конспекте дословно не подтвердить;
  для формулы опереться на Nentchev §4.1.3.)

### 7.6. Clean-room заметка

Все четыре семейства — давно опубликованные стандартные методы. Базовая
математика (поворот/масштаб, структурный тензор, кригинг, Dijkstra, MDS,
P1-градиенты) — public domain. **ВАЖНО про steering kernels:** на конкретные
продуктовые реализации Milanfar/Takeda есть патенты US (напр. 7,889,950;
8,264,614; 8,755,636) — это патенты на системы/устройства, не на опубликованную в
IEEE TIP математику. Для портфельной чистоты **не копировать код/конвейеры** из
этих реализаций; формулу структурного тензора и анизотропного ядра брать из статьи
IEEE TIP 2007 / диссертации и реализовать самостоятельно по TIN. Коммерческое
использование — отдельно с юристом. LVA-кригинг и геометрическая анизотропия —
академическая классика без патентных флагов. Метод смешивания через когерентность
структурного тензора — публичный приём (steering-литература), не самодельная
эвристика; конкретную функцию `a(c)` без источника → STOP/калибровать.

### 7.7. Подводные камни

- Соглашение угла (азимут vs матем.; major/minor) расходится — фиксировать одно,
  иначе склон «повернётся» на 90°.
- Anisotropy ratio в квадрате расстояния — большой a_max → почти-вырожденная
  метрика и переэкстраполяция (артефактные «полосы»). Ограничить a_max, привязать
  к c.
- Структурный тензор шумит на тонких гранях (g_f ~ 1/(2A)) → площадь-взвешивание
  смягчает, но качество CDT критично; sliver-грани отбрасывать/демпфировать.
- В сёдлах/экстремумах c мала или направление неопределено → плавный переход к
  изотропии (a→1), иначе выдуманное русло.
- LVA non-Euclidean **не** гарантирует положительную определённость — без MDS
  кригинг даёт отрицательные дисперсии. **Не пропускать MDS.**
- Детерминизм: Dijkstra с равными весами и SVD 2×2 → byte-identical; фикс. порядок
  обхода рёбер (по индексам half-edge), tie-break детерминирован.
- **BRACKET:** направленность может вывести значение за коридор контуров сильнее
  изотропии — проверять, что синтетическая 12 м остаётся в 10–15.
- Анизотропная метрика — для ВЕСОВ, не для предикатов; orient2d/inCircle остаются
  точными целыми.
- Steering-ядро Гаусса имеет ∞ носитель — ограничивать соседство k-ring/радиусом.
- Confidence должна отражать и силу направления (c), и интерполяционную
  неопределённость (дисперсия/кросс-валидация).

---

## 8. Поле confidence / неопределённости

### 8.1. Определения

- **Kriging variance σ²_OK** — дисперсия ошибки BLUP; **зависит только от
  вариограммы и геометрии данных, НЕ от значений** (гомоскедастична). Достоинство
  (считается заранее по геометрии TIN) и задокументированный недостаток (не
  отражает локальную изменчивость рельефа).
- **Variogram γ(h)** — мера автокорреляции, `γ(h)=½·E[(Z(x)-Z(x+h))²]`.
- **Interpolation variance (Yamamoto 2000)** — data-dependent альтернатива:
  взвешенное весами кригинга среднее квадратов отклонений данных от оценки.
- **Cross-validation error-distance field (Etherington 2020)** — эмпирическое поле
  из leave-one-out ошибок, нормированных на расстояние до данных; **не требует
  вариограммы** (главный плюс для TIN).
- **Natural neighbour distance δ** — сглаженная мера удалённости от данных.
- **TPU/TVU (CUBE, Calder & Mayer 2003)** — гидрографическая неопределённость
  ИЗМЕРЕНИЙ (не интерполяции); язык per-cell confidence в батиметрии.
- **Confidence field (leadline)** — per-vertex/per-face скаляр; высокий у исходных
  constraint-узлов (Consistency → нулевая ошибка → макс. уверенность), низкий в
  широких зазорах.

### 8.2. Формулы

**OK estimator + system:** `Z*(x0)=Σ w_i z_i`, `Σ w_i = 1`;
`Σ_j γ_ij w_j - μ = γ_i0`, `Σ_j w_j = 1`.

**OK variance:** `σ²_OK(x0) = μ + Σ_i w_i·γ_i0` (зависит только от γ и геометрии).

**Yamamoto interpolation variance:** `s²_O(x0) = Σ_i w_i·(z_i - Z*(x0))²`
(корректна только при w_i ≥ 0).

**Natural neighbour distance:** `δ_ci = (Σ D_ci)/#D_ci`.

**Rate of error:** `r_i = |z_i - ẑ_i|/δ_i` (ẑ_i — leave-one-out оценка).

**Error estimate:** `ê_i = r̂_i·δ_i` (r̂ — интерполированное поле rate-of-error).
confidence ~ обратно к ê.

**IDW веса (для сравнения):** `w_i(x) = D(x,x_i)^(-p)/Σ_j D(x,x_j)^(-p)` — сам по
себе НЕ даёт неопределённости.

**Эвристика confidence для TIN (синтез публичных драйверов, подлежит калибровке):**

```
C(v) = exp( -[α·(d(v)/d_ref)² + β·κ(v)/κ_ref] ) / (1 + γ·(1/ρ(v))),  C∈(0,1]
```

`d(v)` — расстояние до ближайшего constraint-ребра/узла (DCEL); `κ(v)` — кривизна
(морфологическая неоднозначность); `ρ(v)` — плотность исходных данных в k-кольце;
α,β,γ,d_ref,κ_ref — калибруемые. У исходных узлов d=0 ⇒ C=1.

### 8.3. Алгоритм (TIN): конфигурационная confidence (distance/density)

1. Для новой вершины v определить инцидентную грань/окружение в DCEL.
2. Обходом half-edge найти constrained-рёбра и исходные узлы; `d(v)` — мин.
   расстояние до ближайшего constraint (double — метрика, не предикат). Считать до
   **рёбер**, не только узлов.
3. Плотность ρ(v): k-кольцо через twins, число исходных узлов / суммарная площадь.
4. u_config растёт с d(v) и 1/ρ(v) (Amante & Eakins 2016).
5. Нормировать в C∈(0,1]; исходные узлы → C=1.
6. Экспорт per-vertex C; рендер — прозрачность/штриховка.

Детерминированно (фикс. порядок DCEL).

### 8.4. Алгоритм (TIN): Etherington cross-validation error-distance field

1. Leave-one-out: для каждого исходного узла исключить и интерполировать ẑ_i тем же
   TIN-методом, что в продакшене.
2. δ_i — среднее расстояние до смежных по ребру исходных узлов (half-edge).
3. `r_i = |z_i - ẑ_i|/δ_i`.
4. Поле r̂ интерполяцией r_i по TIN.
5. Для новой вершины v: `ê_v = r̂_v·δ_v`.
6. `C = 1/(1+ê/ê_ref)`; экспорт. Инвариант: у исходных узлов δ→0, C→1.

Главный плюс: **не нужна вариограммная модель** (которую на скудном чарте трудно
подобрать честно).

### 8.5. Публичные источники

- **Cressie, N.A.C. (1993).** Statistics for Spatial Data, rev. ed. Wiley.
  Гл. 3. DOI:10.1002/9781119115151.ch3. (verified)
- **Goovaerts, P. (1997).** (см. 7.5). ISBN 978-0195115383. (verified)
- **Data interpolation with Kriging — Coastal Wiki.**
  coastalwiki.org/wiki/Data_interpolation_with_Kriging. (verified — формулы OK
  eq.7/9/11/12.)
- **Yamamoto, J.K. (2000).** An Alternative Measure of the Reliability of Ordinary
  Kriging Estimates. *Mathematical Geology*, 32(4), 489–509.
  DOI:10.1023/A:1007577916868. (verified)
- **Heuvelink, G.B.M. & Pebesma, E.J. (2002).** Is the ordinary kriging variance
  a proper measure of interpolation error? *Proc. 5th Int. Symp. Spatial Accuracy
  Assessment*, RMIT, 179–186. (verified)
- **Journel, A.G. (1994).** Modeling Uncertainty: Some Conceptual Thoughts. В
  Dimitrakopoulos (ed.), *Geostatistics for the Next Century*, Kluwer, 30–43.
  DOI:10.1007/978-94-011-0824-9_5. (verified — первоиздатель Kluwer, не Springer.)
- **Etherington, T.R. (2020).** Discrete natural neighbour interpolation with
  uncertainty using cross-validation error-distance fields. *PeerJ Computer
  Science*, 6, e282. DOI:10.7717/peerj-cs.282 (open access). (verified — формулы
  δ, r, ê прочитаны verbatim.)
- **Amante, C.J. & Eakins, B.W. (2016).** Accuracy of Interpolated Bathymetry in
  Digital Elevation Models. *J. Coastal Research*, 76(sp1), 123–133.
  DOI:10.2112/SI76-011. (verified — uncertainty растёт с distance/slope/curvature,
  падает с density.)
- **Sibson, R. (1981).** A brief description of natural neighbour interpolation. В
  Barnett (ed.), *Interpreting Multivariate Data*, Wiley, 21–36. (verified)
- **Calder, B.R. & Mayer, L.A. (2003).** Automatic processing of high-rate,
  high-density multibeam echosounder data (CUBE). *G-Cubed*, 4(6), 1048.
  DOI:10.1029/2002GC000486. (verified — domain-контекст per-node uncertainty, НЕ
  метод к копированию.)

### 8.6. Clean-room заметка

Все методы публичные с DOI/URL. Кригинг и кригинг-дисперсия — учебниковая классика
(Cressie 1993, Goovaerts 1997), public-domain математика. Etherington 2020 —
open-access (CC-BY). Yamamoto 2000 — взвешенный разброс, не патентоспособен.
Amante & Eakins 2016 — работа NOAA/CIRES, публичная. Натуральное соседство —
Sibson 1981, public domain. **CUBE приводится как domain-язык per-cell
uncertainty, НЕ как метод к реализации** (мы про интерполяционную, не
измерительную неопределённость). **Стоп-флаг:** конкретная функциональная форма
эвристики confidence (exp-decay композиция d/ρ/κ) — инженерная композиция
публично задокументированных драйверов ошибки, **не** воспроизведение чужого
алгоритма; калибровать эмпирически, не выдавать за опубликованный метод. Если
захочется ввести непубличную эвристику — STOP. Расстояния для confidence — метрика
(double допустим), но **не** в топологических предикатах.

### 8.7. Подводные камни

- **Гомоскедастичность σ²_OK:** одинакова для плоского дна и обрыва при той же
  геометрии. Как ЕДИНСТВЕННАЯ мера — задокументированная ошибка (Journel 1994;
  Heuvelink & Pebesma 2002). Нужен data-dependent слой (Yamamoto / кривизна).
- Кригинг требует вариограммы; на скудном контуре её честно оценить трудно — риск
  самообмана. Etherington (без вариограммы) безопаснее.
- IDW и линейная интерполяция по грани **не** дают неопределённости — confidence
  строить отдельным слоем.
- Yamamoto корректна только при w_i ≥ 0 (отрицательные веса при кластеризации
  ломают).
- Красивое поле НЕ доказывает калибровку → reliability-проверка (бины C vs RMSE по
  held-out DTM).
- Не путать неопределённость ИЗМЕРЕНИЯ (TPU/TVU/CUBE) с ИНТЕРПОЛЯЦИИ.
- Расстояние до constraint считать до **рёбер**, не только узлов (длинное ребро
  далеко от вершин всё ещё близко к данным).
- Детерминизм: byte-identical при том же чарте; фикс. порядок half-edge.
- Граница экстраполяции (вне выпуклой оболочки данных): любая мера занижает реальную
  ошибку → отдельная маска / минимальный C.
- Нормировки d_ref/κ_ref/ê_ref калибровать, не брать с потолка (иначе magic numbers).

---

## 9. Интерполяция на гранях TIN

### 9.1. Определения

- **Барицентрические координаты (λ0,λ1,λ2)** — точка как взвешенная сумма вершин,
  λ_i≥0, Σ=1.
- **C0 / C1** — C0: поверхность непрерывна (нет разрывов высоты); C1: непрерывны и
  первые производные (нет изломов на рёбрах).
- **Террасы (terracing/faceting)** — артефакт линейной TIN-интерполяции: плоские
  наклонные фасеты с разрывным наклоном на рёбрах, «ступенчатый» рельеф на slope и
  угловатые изолинии.
- **Bernstein-Bezier (BB) форма** — полином степени n на симплексе через базис
  Бернштейна и контрольные ординаты.
- **Естественные соседи** — точки, чьи ячейки Вороного граничат с ячейкой запроса.
- **Sibson-координаты** — доля «украденной» площади Вороного, нормированная.
- **Трансфинитная интерполяция / Coons** — по граничным КРИВЫМ области (Boolean
  sum).

### 9.2. Формулы

**Линейная барицентрическая (плоскость через 3 вершины) — Стадия-3 reference:**

```
z(P) = λ0·z0 + λ1·z1 + λ2·z2,  λ0+λ1+λ2 = 1
λ0 = A(P,V1,V2)/A;  λ1 = A(V0,P,V2)/A;  λ2 = A(V0,V1,P)/A,  A(·)=½·orient2d(·)
```

C0, не C1. Внутри грани `z(P) ∈ [min(z_i), max(z_i)]` (выпуклая комбинация при
λ_i≥0) → прямо поддерживает **bracket**. λ_i выражены через точный orient2d:
числители/знаменатель — точные __int128, деление один раз при оценке.

**Линейный градиент грани:** постоянный вектор; решается из
`(V1-V0)·grad = z1-z0`, `(V2-V0)·grad = z2-z0`; знаменатель `2A`. Разрывен на
рёбрах → причина террас и основа per-face slope/flow.

**Sibson NN (C0):** `f(x) = Σ_i λ_i(x)·z_i`, `Σ λ_i = 1`, `Σ λ_i p_i = x`
(local-coordinate property = линейная точность). C1 всюду, кроме узлов (C0);
значение всегда в диапазоне использованных z_i.

**Sibson C1 (gradient-blend):** `I1(x) = Σ_i λ_i(x)·(z_i + ½·g_iᵀ(x-p_i))`
(квадратичная точность; в общем виде НЕ строго C1 — истинно C1 даёт Farin BB-cubic).

**Clough-Tocher (HCT):** грань делится центроидом на 3 микро-треугольника; на
каждом кубика `p(b) = Σ_{i+j+k=3} c_ijk·B³_ijk(b)`,
`B³_ijk(b) = (3!/(i!j!k!))·b0^i b1^j b2^k`. 10 DOF/пэтч обеспечивают C1 внутри и
между гранями; reduced-HCT линейно интерполирует кросс-граничную производную по
ребру.

**Coons (билинейный, по 4 кривым):**

```
x(u,v) = (1-u)c0(v) + u·c1(v) + (1-v)d0(u) + v·d1(u)
         - [1-u  u]·[[x00 x01],[x10 x11]]·[1-v  v]ᵀ
```

Определён на ЧЕТЫРЁХУГОЛЬНИКЕ, не на треугольной грани напрямую.

### 9.3. Алгоритм (TIN): линейная барицентрика (per-face) — основной Стадии 3

1. Локализация: найти грань T, содержащую P (point-location по DCEL; знак orient2d
   по 3 рёбрам).
2. Три знаковые площади под-треугольников через точный orient2d (__int128).
3. λ_i = площадь_i / полная (одно деление; до этого всё целое).
4. `z(P) = Σ λ_i z_i`. Градиент грани — 2×2 один раз на грань (кэш).
5. Опц.: confidence = f(расстояние до ближайшей вершины / плотность).

O(1) на запрос после локализации; локализация O(log n) или O(1) маршем.
Уважает все исходные вершины и constrained edges автоматически.

### 9.4. Алгоритм (TIN): Clough-Tocher (reduced HCT) C1 поверх CDT

1. Градиент g_v в каждой вершине: взвешенный МНК-план по 1-кольцу (half-edge).
2. Центроид C + 3 микро-треугольника на грань.
3. BB-ординаты по краям из (z_v, g_v).
4. Кросс-граничные производные (reduced: линейная интерполяция вдоль ребра) → C1
   между соседними гранями.
5. Центральная ордината из C1 между тремя микро-пэтчами.
6. Оценка: локализовать грань → микро-треугольник → кубика в BB-форме.

Препроцессинг O(n), оценка O(1). Новый модуль (Open/Closed), не трогает cdt/dcel.
**РИСК bracket:** C1-кубика может дать overshoot за [min,max] вершин у резких
стенок → **счётчик нарушений обязателен**; при нарушениях — monotone/positivity-
preserving вариант или локальный откат к линейной.

### 9.5. Публичные источники

- **Sibson, R. (1981).** (см. 8.5). (verified — первоисточник NN.)
- **Sibson, R. (1980).** A vector identity for the Dirichlet tessellation. *Math.
  Proc. Camb. Phil. Soc.*, 87(1), 151–155. DOI:10.1017/S0305004100056589.
  (verified — local-coordinate property.)
- **Clough, R.W. & Tocher, J.L. (1965).** Finite Element Stiffness Matrices for
  Analysis of Plates in Bending. *Proc. Conf. Matrix Methods in Structural
  Mechanics*, Wright-Patterson AFB, 515–545. (verified — первоисточник HCT;
  материалы часто датируют 1966.)
- **Farin, G. (2002).** Curves and Surfaces for CAGD, 5th ed. Morgan Kaufmann.
  ISBN 978-1-55860-737-8. (verified — барицентрика, треугольные Bezier, BB,
  Coons, Farin BB-cubic NN.)
- **Park, S.W., Linsen, L., Kreylos, O., Owens, J.D. & Hamann, B. (2006).**
  Discrete Sibson Interpolation. *IEEE TVCG*, 12(2), 243–253.
  DOI:10.1109/TVCG.2006.27. (verified — пример, почему «быстрый Sibson»
  растеризует → конфликт с TIN-only.)
- **Tinfour** — Natural Neighbor Interpolation (Apache-2.0).
  gwlucastrig.github.io/TinfourDocs/NaturalNeighborIntro. (verified — permissive,
  в отличие от CGAL/GPL.)
- **ESRI ArcGIS Pro** — How Surface Contour works (артефакты линейной TIN).
  (verified.)
- **HCT element — DefElement.** defelement.org/elements/hsieh-clough-tocher.html.
  (**uncertain** — определяет HCT/DOF/C1-условия, но centroid-split и BB-структуру
  явно НЕ излагает; для них опереться на Farin / Clough-Tocher 1965.)

> **Стоп-флаг (clean-room):** источник C1-NN «Bobach, Farin, Hansford, Umlauf …»
> при верификации **отклонён** (смешаны две работы и неверные авторы/URL).
> Корректные атрибуции: C1 NN-интерполянт `I1(x)=Σλ_i(z_i+½g_iᵀ(x-p_i))` —
> **самого Sibson (1981)** («Sibson's C1 interpolant»); истинно C1 BB-cubic
> вариант — **Farin, G. (1990)**, «Surfaces over Dirichlet tessellations», *CAGD*
> 7; C2-вариант — **Hiyoshi & Sugihara (2004)**, ICCSA 2004. «Natural neighbor
> interpolation and order of continuity» — **Bobach & Umlauf (2006)**, GI LNI
> (вторичный обзор). Перед `GLOSSARY.md` использовать эти, не отклонённую запись.

### 9.6. Clean-room заметка

Все методы — классические, десятилетиями опубликованные, патентно чистые.
Барицентрика/линейная TIN — фундаментально (Möbius), public domain. Clough-Tocher
(1965) — 60 лет в обороте, есть в SciPy (BSD) и учебниках. Sibson NN (1980/1981) —
public domain, реализован в Tinfour (Apache-2.0). Coons — 1960-е. **CGAL содержит
NN, но GPLv3 — НЕ смотреть его код** (constraint §4); формулы брать из статей/
учебников. **Trip-wire:** «discrete Sibson» через пиксельный буфер — растровая
дискретизация, против TIN-only (§2) — STOP. Точная «украденная площадь» Sibson
строит точки пересечения окружностей — против инварианта «no constructed
intersection points» (§3); это структурное свойство, не FP-фикс ⇒ брать NN только
с явным решением, как считать веса в рамках точных предикатов, иначе **отказать**.

### 9.7. Подводные камни

- Линейная — НЕ C1: разрывный градиент → террасы на slope и угловатые изолинии.
  Мотивация Стадии 4; не выдавать линейный slope за «гладкий».
- Clough-Tocher overshoot: C1-кубика может выйти за [min,max] у стенок → риск
  bracket; обязателен счётчик нарушений, при необходимости monotone-вариант.
- Sibson NN vs constrained edges: базовый игнорирует обязательные рёбра CDT →
  «протекание» через стенку/контур, нарушение consistency/bracket. Структурный
  конфликт с архитектурой leadline.
- Sibson требует точек пересечения окружностей → против «no constructed
  intersection points»; «discrete Sibson» лечит растеризацией → против TIN-only.
  Тупик без отдельного решения.
- Оценка вершинных градиентов (CT, C1-NN) шумна на разреженных данных — лишняя
  степень свободы / источник артефактов.
- Coons билинейный: складки касательной на границах; не определён на треугольнике
  без обобщения (треугольные Coons — Arnal & Lluch, вне v1-scope).
- Детерминизм: обход 1-кольца в фикс. half-edge порядке, без hash-order.
- Гладкие методы (CT, NN) визуально маскируют неопределённость → показывать
  confidence отдельно.
- barycentric/площади точны в целых, но финальное z(P) рационально → фикс. порядок
  и округление при экспорте.

### 9.8. Гладкий апскейл: нормаль-based тесселяция vs истинный C1, и сохранение breakline

**Контекст.** Апскейл (дробление грани на под-треугольники с оценкой z в под-вершинах)
сам по себе НЕ даёт гладкости — он лишь мелко рисует ту функцию, что задана. Если базовая
оценка C0-на-рёбрах (P1 ИЛИ per-vertex MLS-поправка), исходные рёбра остаются ВИДНЫ как
изломы НАКЛОНА (faceting), даже когда ступенька высоты убрана. Чтобы рёбра ИСЧЕЗЛИ, нужна
непрерывность наклона (C1/G1) поперёк свободных рёбер при СОХРАНЁННОМ разрыве на breakline.

**Нормаль-based тесселяция (для силуэтов 3D-моделей — НЕ heightfield):**

- **Curved PN triangles** (Vlachos, Peters, Boyd, Mitchell 2001): грань → кубический
  треугольник Безье (10 контрольных точек) из 3 вершин + 3 нормалей; нормаль для шейдинга —
  отдельная квадратичная. Честный статус (цитаты статьи): «smoother, though *not necessarily
  everywhere tangent continuous*, silhouette»; «normal continuity of neighboring facets is
  *restricted to the shared vertices*». Геометрия **C0 поперёк рёбер**, не G1. Важно — авторы
  сами: «*smooth interpolating schemes often generate extraneous creases*» (Fig.12): истинный
  C1 даёт настоящую гладкость, но может «звенеть»/overshoot.
- **Phong tessellation** (Boubekeur & Alexa 2008): проекция точки на 3 касательные плоскости
  вершин + барицентрический бленд; квадратика, дешевле PN, shape-factor α между плоским и
  выгнутым. Цитата: «the collection of quadratic patches *forms a C0 continuous surface* …
  *Across edges or vertices the tangents are not continuous*». Снова **только C0**.
- **Непригодны для нашего heightfield по построению:** оба — параметрические 3D-патчи, они
  **двигают xy** (вспучивают силуэт). У нас z=f(x,y) на ФИКСИРОВАННОЙ решётке, оригиналы и
  constrained-рёбра неприкосновенны (originals-exact). Сдвиг xy ломает решётку и стену. Брать
  как есть нельзя; ценны как ориентир (нормаль-based) и честный контрпример в статью.

**Истинный C1 над heightfield (подходит):**

- **Clough-Tocher (reduced HCT)** — §9.4: истинно C1 поперёк рёбер, z=f(x,y), оригиналы точны.
- **Farin BB-cubic NN** (Farin 1990) — истинно C1, но NN «протекает» сквозь constrained-рёбра (§9.7).
- **Gregory / Chiyokura–Kimura 1983** — G1-сшивка независимыми cross-boundary производными; для
  heightfield+треугольников избыточна, но фиксирует механизм согласования касательных на шве.

**Сохранение breakline (для любой C1-схемы):** ребро с пометкой crease (wall-флаг ИЛИ dihedral-
порог — механизм 055) **исключается** из согласования cross-boundary производных: наклоны через
него НЕ сшиваются, разрыв сохраняется (стена = vertical fault, бровка по контуру). Тот же crease-
tagging, что в 055/057; sharp-feature по dihedral — стандарт (X3D creaseAngle; piecewise-smooth
subdivision — Hoppe 1994, DeRose 1998 semi-sharp creases).

**Вывод (выбор метода).** Единственный из обследованных, дающий ИСТИННЫЙ C1 на heightfield с
неприкосновенным xy — **Clough-Tocher reduced-HCT** (C1-кандидат эксперимента, с bracket-кламп +
счётчиком overshoot, §9.4/9.7). PN/Phong обследованы и отложены (только C0 + двигают xy).

**Источники (verified 2026-06-21):**

- **Vlachos, A., Peters, J., Boyd, C. & Mitchell, J.L. (2001).** Curved PN Triangles. *Proc. 2001
  Symp. Interactive 3D Graphics (I3D '01)*, 159–166. DOI:10.1145/364338.364387. (verified — текст
  PDF, цитаты про tangent-continuity сверены вручную.)
- **Boubekeur, T. & Alexa, M. (2008).** Phong Tessellation. *ACM TOG* 27(5), SIGGRAPH Asia 2008,
  Art. 141. (venue + цитата про C0 verified по PDF; **точный DOI/номер статьи — сверить**.)
- **Chiyokura, H. & Kimura, F. (1983).** Design of Solids with Free-Form Surfaces. *ACM SIGGRAPH
  Computer Graphics* 17(3), 289–298. (G1 Gregory cross-boundary; abstract по вторичным источникам,
  **первичный текст не читал — uncertain**.)
- **Hoppe, H. et al. (1994).** Piecewise Smooth Surface Reconstruction. *SIGGRAPH '94*. (sharp-edge
  tagging — **первоисточник не верифицировал, ориентир**.)

### 9.9. Критерии гладкости и излома — КАК МЕРИТЬ ПРАВИЛЬНО (канон проекта)

> Заведено после ошибки: метрика «двугранный угол **конечной разностью на 25%-в грани**» (057) дала
> НЕВЕРНЫЙ вывод «наив глаже любого апскейла». У ИЗОГНУТОГО C1-патча она ловит кривизну (само
> сглаживание) и пишет её в «излом» → штрафует C1 за пользу. Ниже — правильные критерии, проверены на
> минимальном примере (квадрат 10 м, диагональ A-C=5 м, B-D=7 м, вертикальные нормали;
> `tools/ct_square_demo.cpp`, P1 vs Clough-Tocher).

**Два РАЗНЫХ вопроса — два инструмента.**

**1. ИЗЛОМ (локально, на ребре) — двугранный угол между нормалями двух граней.**
`θ_e = ∠(n(f1), n(f2))`, n — нормаль реконструированной поверхности у ребра. C0-фасеты: θ_e = угол
между фасетами; **C1 ⟺ θ_e = 0**. Для ИЗОГНУТОЙ поверхности нормаль брать **аналитическим градиентом**
в точке ребра (`cloughTocherGradAt`), НЕ конечной разностью на отступе. Пример: **P1 = 31.6°, CT = 0.0°**.
Источник: Grinspun et al. (2003) «Discrete Shells» (bend angle); X3D/ISO `creaseAngle`.

**2. ГЛАДКОСТЬ (глобально) — изгибная энергия (thin-plate):**
`E_bend = ∫(z_xx² + 2·z_xy² + z_yy²) dA` — интеграл квадрата кривизны (минимизируется thin-plate
сплайнами). Пример: **P1 = 37.9, CT = 8.8** (карта: у P1 вся энергия на ребре, у CT размазана).
- **Связь излом↔гладкость:** у кусочно-линейной P1 эта энергия ВСЯ на рёбрах, `= Σ_рёбер θ_e²·||e||`
  (Grinspun). Для TIN «гладкость» и «излом» — одно и то же: энергия = сумма изломов².
- У C0-поверхности `E_bend ∝ 1/h` (расходится при измельчении — импульс на изломе), у C1 — сходится:
  формальный тест C0-vs-C1.
Источники: Surface fairing (Wikipedia, verified-поиск); Kobbelt (2000) «Geometric fairing of irregular
meshes», CAGD 18(4) (verified-поиск); Grinspun et al. (2003) «Discrete Shells», SCA (verified-поиск);
Wardetzky et al. (2007) «Discrete Quadratic Curvature Energies» (verified-поиск); thin-plate — Duchon
(1977). Формулы стандартные (учебник), полные тексты не транскрибировал.

**НЕ годится (проверено на примере):**
- **Дирихле / membrane `∫|∇z|²`** — мерит растяжение, не изгиб. P1 = 7.70 ≈ CT = 9.82 (даже ВЫШЕ у CT —
  наклон не пропал). Не различает фасеты и гладь; «меньше = глаже» соврал бы, что P1 глаже. НЕ брать.
- **Конечная разность на фикс. отступе** (ошибка 057) — у изогнутого патча мешает кривизну с изломом,
  смещена в пользу плоского P1.

**КАНОН:** излом → двугранный угол нормалей (аналитический градиент); гладкость → изгибная энергия
`∫Hessian²` (число + карта концентрации). Метрику само-теста 057 заменить на эти две.

---

## 10. Контуринг (извлечение изобат) из TIN

### 10.1. Определения

- **Изобата (isobath/contour)** — линия постоянной глубины z=L; для TIN —
  пересечение кусочно-линейной поверхности с горизонтальной плоскостью z=L.
- **Per-face slicing** — сегмент изобаты внутри грани как пересечение её плоскости
  с z=L (отрезок между двумя точками выхода на рёбрах).
- **Точка выхода** — точка на ребре, где высота линейно достигает L;
  `t = (L-z_a)/(z_b-z_a)`.
- **Классификация вершины** — `sign(z_i - L)` → below / above / on.
- **Face-marching / contour tracing** — переход в соседнюю грань через twin
  half-edge пересечённого ребра.
- **Седловая неоднозначность** — проблема quad-ячеек; на треугольнике **не**
  возникает (единственный линейный интерполянт).
- **Break-line / грань-стена** — constrained ребро (quay wall); в плане может
  иметь нулевую проекционную площадь (вертикаль), тогда контур идёт вдоль ребра.
- **Seed set** — малое множество стартовых рёбер (по одному на компоненту;
  van Kreveld et al. 1997).
- **Classification degeneracy** — вырождение знака предиката (z вершины == L),
  решается символическим возмущением, **не epsilon**.

### 10.2. Формулы

**Точка выхода (линейная интерполяция):**

```
t = (L - z_a)/(z_b - z_a),  P = A + t·(B - A),  0 < t < 1
```

Знаменатель `z_b - z_a != 0` гарантирован классификацией. **t — constructed
координата** для рендера/геометрии; в leadline сам ЗНАКОВЫЙ предикат (above/below)
точный целочисленный, а t как новая вершина допустима только строго внутри
грани/на ребре, без построения точек пересечения рёбер.

**Знаковая классификация (точный предикат):** `sign_i = sign(z_i - L) ∈ {-1,0,+1}`
(целочисленно; z_i квантовано COMF/SOMF, L в той же сетке).

**Конфигурация грани:** `crossEdge(e=(i,j)) ⇔ sign_i·sign_j < 0`. В невырожденной
грани ровно 0 или 2 пересечённых ребра.

**План-площадь (детектор грани-стены):** `2·Area_xy = orient2d(A,B,C)`;
`== 0 ⇒` нулевая проекционная площадь ⇒ грань вырождена в плане (вертикальная
стена) → не slice-ить интерполяцией, контур наследуется вдоль ребра.

### 10.3. Алгоритм (TIN): per-face slicing + face-marching

**Per-face slicing одной грани:**

1. Классифицировать 3 вершины точным целочисленным сравнением.
2. Все одного знака → изобата не проходит, выход.
3. Найти 2 ребра с crossEdge.
4. Точки выхода через t.
5. Вернуть сегмент P1→P2 (с привязкой к half-edge входа/выхода).
6. Ориентировать консистентно («глубже справа») по знаку orient2d/градиента.

**Face-marching трассировка:**

1. Старт из пересечённого ребра (seed set или скан), отметить посещённым.
2. Сегмент в текущей грани; конец на выходном ребре.
3. Перейти через twin half-edge выходного ребра.
4. Выходное ребро → входное; следующий сегмент.
5. Пока не вернёмся к старту (замкнутый) или twin не граничный/null (открытый у
   края).
6. Помечать пройденные рёбра (visited-флаг), каждый контур обходить один раз.
7. Если выходное ребро — break-line/стена с нулевой план-площадью: не
   интерполировать через грань-стену, вести контур вдоль ребра стены, продолжить
   на другой стороне.

Lookup-таблицы конфигураций **не нужны** (треугольник даёт единственный сегмент).
Соседство — twin half-edge DCEL, не индексная арифметика сетки. Детерминированный
порядок half-edge → byte-identical полилинии.

### 10.4. Алгоритм (TIN): вырождения через Simulation of Simplicity

**Уровень через вершину (sign_i = 0):**

1. Обнаружить z_i == L.
2. Не строить точку и не делить на ноль: символическое возмущение
   `L → L + ε·f(index)`, порядок по уникальному индексу вершины (lex-tiebreak).
3. Вершина консистентно трактуется строго above либо below во ВСЕХ инцидентных
   гранях одинаково.
4. После возмущения снова 0 или 2 пересечённых ребра — обычная трассировка.
5. **Не** вводить epsilon в координаты/высоты: возмущение символическое (правило
   выбора знака), целые z не меняются.

**Грань-стена (orient2d == 0):**

1. При входе вычислить orient2d проекций; == 0 → грань вырождена в плане.
2. Не slice-ить (нет 2D-площади, риск деления на ноль в t).
3. Ограниченное ребро с высотами z_top, z_bottom; если `z_bottom ≤ L ≤ z_top` —
   изобата по стене.
4. Сегмент вдоль проекции ограниченного ребра (не поперёк грани).
5. Продолжить face-marching на «земляной» стороне через twin; на стороне стены
   контуры разных уровней складываются в один план-след.
6. Стена — barrier: трассировка не пересекает constrained ребро насквозь.

### 10.5. Публичные источники

- **van Kreveld, M., van Oostrum, R., Bajaj, C., Pascucci, V. & Schikore, D.
  (1997).** Contour Trees and Small Seed Sets for Isosurface Traversal. *Proc.
  13th ACM SoCG*, 212–220. DOI:10.1145/262839.269238. (verified)
- **Edelsbrunner, H. & Mücke, E.P. (1990).** Simulation of Simplicity… *ACM TOG*,
  9(1), 66–104. DOI:10.1145/77635.77639. (verified — символическое возмущение, не
  epsilon-tuning.)
- **Lorensen, W.E. & Cline, H.E. (1987).** Marching Cubes… *ACM SIGGRAPH Computer
  Graphics*, 21(4), 163–169. DOI:10.1145/37402.37422. (verified — концептуальный
  прародитель; на 2-симплексе lookup и седловая неоднозначность не нужны.)
- **de Berg, M., Cheong, O., van Kreveld, M. & Overmars, M. (2008).**
  Computational Geometry: Algorithms and Applications, 3rd ed. Springer (DCEL —
  гл. 2). ISBN 978-3-540-77973-5; DOI:10.1007/978-3-540-77974-2. (verified)
- **van Kreveld, M. (1997).** Algorithms for Triangulated Terrains. *SOFSEM '97*,
  LNCS 1338, Springer, 19–36. DOI:10.1007/3-540-63774-5_95. (verified —
  **единственный автор van Kreveld**, не «de Berg & van Kreveld».)
- **Peucker, T.K., Fowler, R.J., Little, J.J. & Mark, D.M. (1978).** The
  Triangulated Irregular Network. *Proc. DTM Symposium*, American Society of
  Photogrammetry, St. Louis, Missouri, 9–11 May 1978, ~516–540. (verified по
  содержанию — контуринг как пересечение поверхности с последовательностью
  горизонтальных плоскостей + per-face tracking. **Venue исправлен**: это DTM
  Symposium / ASP, St. Louis, а не «Auto-Carto IV»; архивный PDF cartogis.org
  нумерует его иначе.)

> **Стоп-флаг (clean-room):** **Heller, M. (1990)**, «Triangulation Algorithms
> for Adaptive Terrain Modeling», *Proc. 4th Int. Symp. Spatial Data Handling*,
> 163–174 — при верификации содержание (per-face извлечение контуров) **не
> подтверждено** по первоисточнику. Тот же тезис подтверждён verified-источниками
> (van Kreveld 1997 SOFSEM; Peucker 1978) — опираться на них; Heller либо
> проверить по тексту, либо снять.

### 10.6. Clean-room заметка

Все методы стандартные, давно опубликованные (Peucker 1978, Lorensen–Cline 1987,
Edelsbrunner–Mücke 1990, van Kreveld 1997, учебник de Berg). Per-face slicing +
линейная интерполяция точек выхода + трассировка по соседним граням —
общеизвестная техника без признаков патентной монополии (базовый marching
cubes/squares — academic prior art с 1980-х; патент GE на сам Marching Cubes
истёк). Symbolic perturbation использовать строго по Edelsbrunner–Mücke, **не как
epsilon-tuning** (запрещено в `CLAUDE.md`). Найденные в поиске патенты
(US 7,216,003; 7,623,702; 11,675,939 про contour/watershed) **не читать и не
использовать** — базовый алгоритм полностью покрыт академическими источниками.
Правила ориентации, tie-break таблицы, формат seed-выборки — строго из цитат выше.

### 10.7. Подводные камни

- Деление на ноль в t при z_a==z_b: возможно ТОЛЬКО при ошибочной пометке
  пересечённого ребра; правильная классификация (строго разный знак) исключает.
  **Не лечить epsilon.**
- Уровень через вершину (sign=0): без SoS контур раздваивается/рвётся на стыке.
  Единое символическое правило по индексу вершины, согласованное во всех
  инцидентных гранях.
- Грань-стена (orient2d==0): не slice-ить как обычную (вырожденный t); контур
  вдоль ребра.
- Седловая неоднозначность: на треугольниках НЕТ; quad-ячейки/растр вернут проблему
  выбора диагонали (+ нарушение запрета растра).
- Ориентация обхода: зафиксировать (глубже слева/справа) — детерминизм и
  согласованность с geomorph-градиентом; правило из цитаты.
- Двойной обход: visited-флаг на half-edge.
- t как constructed: для рендера можно, но НЕ превращать точку выхода в новую
  вершину TIN, если это создаёт построенную точку пересечения рёбер (v1: только
  внутрь грани / на ребро).
- Не путать знаковый предикат (точный целый) и геометрию точки (constructed):
  «проходит/какие рёбра» — точно; только координата выхода — интерполяцией.
- Открытые контуры у края: twin может быть граничным/null — корректно завершать,
  не падать на null.
- Уровень совпал с целой гранью (∇z=0, горизонтальна на L): degeneracy «грань
  целиком на уровне» — разрешать тем же SoS.

---

## 11. Данные

> Уточняет `docs/DATA_SOURCES.md`. **КОНСТИТУЦИОННО (BRIEF §, CLAUDE.md §2):**
> вход чарта — ТОЛЬКО S-57 (DEPARE/DEPCNT/SOUNDG/coastline). Растровая батиметрия
> (EMODnet/GEBCO/BlueTopo/BAG) — ТОЛЬКО held-out правда для валидации, НИКОГДА как
> вход. AIS — только Стадия 5 (routing). Для единой заглавной фигуры держать ОДИН
> регион (несовместимые географии не смешивать).

### 11.1. Батиметрия (правда для валидации) + вход чарта

| Набор | Роль | Разрешение / формат | Лицензия | URL |
|-------|------|---------------------|----------|-----|
| **NOAA ENC (S-57)** | **вход чарта** (DEPARE/DEPCNT/SOUNDG/берег/стенка) | .000; координаты квантованы COMF/SOMF | US public domain | charts.noaa.gov/ENCs/ENCs.shtml; GDAL OGR S-57 драйвер |
| **EMODnet Bathymetry DTM 2024** | held-out truth (Европа, фьорды) | **~1/16 угл.мин (~115 м)**; ESRI ASCII/XYZ/NetCDF-CF/GeoTIFF; WCS `emodnet__mean` | **license per-dataset (часто CC BY 4.0) — проверять metadata** | emodnet.ec.europa.eu/en/bathymetry; ows.emodnet-bathymetry.eu/wcs |
| **EMODnet HR-DTM** | held-out truth (high-res композит) | 1/32…1/512 угл.мин (по data policy провайдера) | per-provider — проверять geonetwork-запись | emodnet-bathymetry.eu/data-products |
| **GEBCO_2024** | глобальный фолбэк-truth | 15 угл.сек; NetCDF4-CF/GeoTIFF/ESRI ASCII | public domain | gebco.net; DOI:10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f |
| **NOAA BlueTopo (NBS)** | held-out truth US + **vertical uncertainty → confidence** | многослойный float GeoTIFF + RAT (elevation+uncertainty+quality+source) | US public domain | nauticalcharts.noaa.gov/data/bluetopo.html; AWS registry.opendata.aws/noaa-bathymetry |
| **NOAA NCEI Multibeam / BAG / DEM** | held-out truth US (источники съёмок) | MBBDB / BAG / GeoTIFF DEM | US public domain | ncei.noaa.gov/maps/bathymetry; AWS S3 mirror |

> **Уточнение DATA_SOURCES.md (важно):** EMODnet — **не** public domain. Атрибуция
> per-dataset; для многих продуктов CC BY 4.0 со строкой: «This data product was
> created by EMODnet … owned by the EU and licensed under CC BY 4.0». Заменить
> «свободно, требуется атрибуция» на точную per-dataset проверку метаданных.
> EMODnet Quality Index / source reference — полезный вход для **confidence**, не
> для глубины. BlueTopo per-node vertical uncertainty (RAT) — естественный
> публичный источник для поля confidence.

### 11.2. AIS (routing, Стадия 5)

| Источник | Формат / схема | Лицензия | URL |
|----------|----------------|----------|-----|
| **Marine Cadastre / NOAA OCM** | суточные `AIS_YYYY_MM_DD.zip` (CSV: MMSI, BaseDateTime, LAT, LON, SOG, COG, Heading, VesselName, IMO, CallSign, VesselType, Status, Length, Width, Draft, Cargo, TransceiverClass); с 2024 — GeoParquet | **открытые данные US Gov, без ограничений** (метку «CC0» уточнить по terms — см. ниже) | coast.noaa.gov/htdata/CMSP/AISDataHandler/2024/index.html; marinecadastre.gov/ais |
| **Danish DMA** | CSV, исторические (PSI act no. 596) | бесплатно по PSI-акту | dma.dk/safety-at-sea/navigational-information/download-data; web.ais.dk/aisdata |
| **Kystverket / BarentsWatch (Норвегия)** | API/потоки; без судов <15 м рыбол. и <45 м прогул. | NLOD | kystverket.no/.../access-to-ais-data; developer.barentswatch.no/docs/category/ais |

> **Уточнение:** точная метка «CC0» для Marine Cadastre AIS при верификации **не**
> подтверждена дословно (источники говорят «open / no restrictions / NOAA open
> data»). Использовать формулировку «US Gov open data, без ограничений» либо
> процитировать актуальный terms-текст, не утверждать «CC0» без сверки.

### 11.3. Регионы для заглавной фигуры (узкий фарватер DEPARE 10–20 + сильный рельеф)

1. **Columbia River entrance (OR/WA, США)** — драгированный бар-канал (~2640 фт),
   резкий контраст канал/банка/эбб-дельта. **Единый US public-domain стек:**
   NCEI BAG/MBES + NOAA ENC (US5/US4) + Marine Cadastre AIS. **Рекомендуется как
   primary** (один регион, одна география).
2. **Дрёбак-зунд / внутренний Осло-фьорд (Норвегия)** — сужение ~500–700 м,
   природно-рукотворный сил (Drøbak Sill ~19.5 м). EMODnet HR-DTM + норвежский AIS
   (BarentsWatch/NLOD). Европейский фолбэк (смешанные лицензии CC BY 4.0 + NLOD).

### 11.4. Публичные источники (данные)

- **IHO — S-57** Ed. 3.1 (Main + Appendix A Object Catalogue).
  iho.int/uploads/user/pubs/standards/s-57/31Main.pdf; …/31ApAch1.pdf. (verified —
  DEPARE/DEPCNT/SOUNDG/coastline; COMF/SOMF.)
- **GEBCO Compilation Group (2024).** GEBCO_2024 Grid.
  DOI:10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f. (verified)
- **NOAA Office of Coast Survey — BlueTopo / NBS; NCEI Viewer; AWS NOAA
  Bathymetry.** (verified — GeoTIFF+RAT с per-cell vertical uncertainty; BAG/MBES —
  upstream источники, не deliverable BlueTopo.)
- **Marine Cadastre (BOEM/NOAA/USCG) — AIS Vessel Traffic.** (verified — CSV +
  GeoParquet; метку лицензии уточнить.)
- **Danish Maritime Authority — AIS (PSI act).** (verified — формат/PSI
  подтверждены; «~3 ТБ» не подтверждено независимо.)
- **Kystverket / BarentsWatch — Access to AIS data (NLOD).** (verified)
- **EMODnet Bathymetry — DTM 2024 release; Terms of Use.** (см. 11.1; **как
  заявлено в исходнике — отклонено**: разрешение ~1/16 угл.мин, не «1/32..1/512»;
  лицензия per-dataset, не блок CC BY 4.0. После правки — валидный источник.)

### 11.5. Clean-room заметка (данные)

Данные: EMODnet per-dataset (часто CC BY 4.0), GEBCO/NOAA/Marine Cadastre public
domain, DMA PSI, BarentsWatch NLOD — все permissive, совместимы с портфельной
целью при корректной атрибуции (для CC BY 4.0 и NLOD атрибуция **обязательна** —
зафиксировать в `THIRD_PARTY.md`). Воспроизводимость: предпочесть прямые
детерминированные URL (NOAA bulk по дате, AWS S3 для NOAA bathymetry, OGC WCS для
EMODnet) + sha256 в манифесте; интерактивные download-app не зашивать в скрипт.
Если домены скачивания заблокированы — генерировать аналитический seabed
(канал + банка + склон + стенка причала) для офлайн-тестов (известная истина для
unit-проверок slope/aspect/тальвегов/confidence).

### 11.6. Подводные камни (данные)

- EMODnet — **не** public domain (CC BY 4.0 per-dataset): занижение требования в
  текущем DATA_SOURCES.md → исправить.
- HR-DTM EMODnet — разная лицензия per-provider; проверять metadata конкретного
  тайла.
- Растровая батиметрия — **только** held-out truth, **никогда** вход. Вход — S-57.
- Точные предикаты — для знаковых решений (CDT, сторона ребра стока), не для
  геоморфометрии (она double).
- AIS-треки шумны (дубли MMSI, скачки, стоянки SOG≈0, смена MMSI) → фильтрация ДО
  оверлея (это preprocessing, не геометрическое ядро).
- Несовместимые географии (EMODnet Европа + Marine Cadastre США) — один регион на
  фигуру.
- Воспроизводимость: прямые URL + sha256, не интерактивные апплеты.

---

## 12. Сводная таблица: метод → публичный источник → стадия leadline

| Метод | Главный публичный источник | Стадия |
|-------|----------------------------|--------|
| Per-face slope/aspect (cross-product нормаль) | OneStopGIS; de Smith et al.; ITC (uncertain) | 4 |
| Vertex-нормаль (площадь/угол/Max-1999) | Max 1999; Thürmer–Wüthrich 1998; Jin et al. 2005 | 4 |
| Растровый slope (валидация) | Horn 1981; Zevenbergen–Thorne 1987 | валидация |
| Profile/plan/tangential кривизна | Peckham 2011; Evans 1980; Krcho 1991 / Mitášová–Hofierka 1993 (tangential) | 4 |
| Дискретные операторы (cot-Лапласиан, Gaussian) | Meyer et al. 2003; Pinkall–Polthier 1993 | 4 |
| Principal curvatures + направления | Rusinkiewicz 2004 | 4 |
| Ridge/valley (extremality) | Ohtake–Belyaev–Seidel 2004; Peucker–Douglas 1975 | 4 |
| Per-face градиент (DDG) | Botsch et al. 2010; de Goes et al. 2013/2016 | 4 |
| D8 / D-infinity | O'Callaghan–Mark 1984; Tarboton 1997 | 4 |
| MFD | Quinn 1991; Freeman 1991; Holmgren 1994 | 4 |
| Surface steepest-descent по TIN | Jones–Wright–Maidment 1990; Driemel et al. 2012; Yu–van Kreveld–Snoeyink 1996 | 4 / 5 |
| Master recursion накопления (TIN) | Tarboton & Baker 2008; Mark 1988 | 4 |
| Facet-Flow Network (SCA на TIN) | Rheinwalt et al. 2019 | 4 |
| SCA = A/b | Moore, Grayson & Ladson 1991 | 4 |
| Channel-initiation (A/b)·S² | Montgomery–Dietrich 1988, 1992 | 4 |
| Constant-stream-drop порог | Tarboton, Bras & Rodriguez-Iturbe 1991 | 4 |
| Тальвеги/гребни / surface networks | Cayley 1859; Maxwell 1870; Pfaltz 1976; Werner 1988; Moretti–Orlandini 2023 | 4 |
| Гладкая трассировка (D8-LTD) | Orlandini et al. 2003; Orlandini–Moretti 2014 | 4 |
| Drainage enforcement (descending chain, tolerance) | Hutchinson 1989; Hutchinson, Xu & Stein 2011; ESRI Topo to Raster | 4 |
| Carving / breaching | Soille et al. 2003; Lindsay 2016; Barnes et al. 2014 | 4 |
| Flat handling | Garbrecht–Martz 1997; Zhang et al. 2018 | 4 |
| TIN drainage-constrained routing | Zhang et al. 2018 | 4 |
| Геометрическая анизотропия | Isaaks–Srivastava 1989; Goovaerts 1997 | 3 / 4 |
| Steering / gradient-guided ядро | Takeda et al. 2007; Takeda 2010 | 3 / 4 |
| LVA-кригинг (non-Euclidean) | Boisvert–Deutsch 2011; Boisvert, Manchuk & Deutsch 2009 | 3 / 4 |
| P1 постоянный градиент | Nentchev §4.1.3; Guermond (uncertain) | 3 / 4 |
| Kriging variance (confidence) | Cressie 1993; Goovaerts 1997; Coastal Wiki | 3 / 4 |
| Interpolation variance (data-dependent) | Yamamoto 2000 | 3 / 4 |
| Cross-validation error-distance (TIN confidence) | Etherington 2020 | 3 / 4 |
| Драйверы неопределённости батиметрии | Amante & Eakins 2016 | 3 / 4 |
| Per-cell uncertainty (domain-язык) | Calder & Mayer 2003 (CUBE) | 3 / 4 |
| Линейная барицентрика (Стадия-3 reference) | Möbius (фундаментально); Farin 2002 | 3 |
| Clough-Tocher C1 | Clough–Tocher 1965; Farin 2002 | 3 / 4 |
| Natural neighbor (Sibson) | Sibson 1980, 1981; Farin 1990 (C1) | 3 (с оговорками) |
| Per-face slicing + face-marching контуринг | Peucker et al. 1978; van Kreveld 1997; de Berg et al. 2008 | 3 |
| Marching cubes (прародитель) | Lorensen–Cline 1987 | 3 |
| Simulation of Simplicity (вырождения) | Edelsbrunner–Mücke 1990 | 3 (контуринг) |
| Точные предикаты orient2d/inCircle | Shewchuk 1997 | все (топология) |
| Вход чарта (S-57) | IHO S-57 Ed. 3.1 | ingest |
| Held-out batimetry | GEBCO 2024; EMODnet; NOAA BlueTopo/NCEI | валидация |
| AIS (routing) | Marine Cadastre; DMA; Kystverket/BarentsWatch | 5 |
| Коррекция плоских треугольников (flat-triangle) | Ware 1998; Edelsbrunner–Mücke 1990 | 3 / 4 |
| Замкнутый контур → банка/яма (geomorphometric extremum) | Wood 1996; USGS topo symbols | 4 |
| Coons patch (трансфинитный интерполянт) | Coons 1967; Farin 2002; PLOS One 2020 (треуг.) | 4 (гипотеза) |
| Сглаживание контуров (пост-v1) | axial splines IJGIS 2023 | §8.3 / пост-v1 |

---

## 13. Открытые вопросы / стоп-флаги (clean-room) — свод

Места, где источник отклонён, не подтверждён verbatim, или конкретный под-шаг без
публичной цитаты. Перед реализацией соответствующего шага — найти источник или
согласовать с автором, **не выдумывать**:

1. **FFN multi-edge SCA split (раздел 5):** точные веса разбиения между несколькими
   downslope-рёбрами за пейволлом; либо достать полный Rheinwalt 2019, либо
   спроектировать из первых принципов и цитировать конструкцию.
2. **Tangential curvature (раздел 3/6):** не приписывать ZT 1987; источник —
   Krcho 1991 / Mitášová–Hofierka 1993.
3. **C1 natural-neighbor (раздел 9):** запись «Bobach, Farin, Hansford, Umlauf»
   отклонена; использовать Sibson 1981 (C1-интерполянт), Farin 1990 (BB-cubic),
   Hiyoshi–Sugihara 2004 (C2).
4. **Per-face градиент DDG (раздел 3):** «Crane et al. 2016» отклонён; использовать
   de Goes et al. 2013/2016, Crane 2019.
5. **Heller 1990 (раздел 10):** содержание не подтверждено по первоисточнику;
   опираться на van Kreveld 1997 / Peucker 1978.
6. **Moretti–Orlandini 2023 (раздел 6):** термины «LANDMARK», «average rejunction
   length» и точное определение тальвега не подтверждены verbatim (paywall);
   сверить по open-access PDF.
7. **Hormann 1969 (раздел 6):** нем. оригинал без доступного текста (uncertain).
8. **Функция `a(c)` смешивания изо↔анизо (раздел 7):** конкретная форма без
   источника → калибровать/цитировать.
9. **Эвристика confidence `C(v)` (раздел 8):** exp-decay композиция d/ρ/κ —
   инженерная, не опубликованный метод; калибровать по held-out DTM.
10. **EMODnet лицензия/разрешение (раздел 11):** per-dataset, ~1/16 угл.мин —
    проверять metadata; обновить DATA_SOURCES.md.
11. **Marine Cadastre AIS «CC0» (раздел 11):** метка не подтверждена verbatim;
    использовать «US Gov open data».
12. **Steering kernels патенты (раздел 7):** не копировать продуктовый код
    Milanfar/Takeda; реализовывать из IEEE TIP 2007; коммерческое использование —
    с юристом.
13. **CGAL / TauDEM / RichDEM / SAGA код:** GPL — **не открывать и не копировать**;
    только опубликованные формулы.
14. **Построение точек выхода / пересечения (разделы 4, 9, 10):** конструирование
    новых точек на рёбрах/пересечениях выходит за рамки v1 (BRIEF §8) — STOP и
    согласование.
15. **Contour-artefacts via constrained edges (раздел 14.1):** смежная работа
    *Computers & Geosciences* (2009) — автор/DOI не сверены verbatim; подтвердить
    перед опорой. Основной метод flat-triangle — Ware 1998 (сверен).
16. **Triangular Coons (раздел 14.3):** операторы Side-Vertex/Side-Side из PLOS One
    2020 — сверить формулу по тексту перед реализацией. Критерий «где патч безопасен»
    (качество грани) — собственный публичный (min-angle / aspect ratio); без источника
    не выдавать за опубликованный метод, калибровать по held-out DTM.
17. **Сглаживание контуров (раздел 14.4):** пост-v1 (BRIEF §8.3 «hydrographer's
    look») — НЕ начинать в v1; источник зафиксирован про запас.

---

## 14. Картографические пост-операции над TIN и контурами (flat-triangle, замкнутый контур, сглаживание, Coons)

Группа давно опубликованных картографических / геоморфометрических приёмов. Каждый —
публично задокументированная проблема + публичный метод + цитата. Где у метода нет
верифицированного публичного источника на конкретный под-шаг (порог, критерий качества) —
он помечен стоп-флагом (§13) и калибруется как собственное инженерное решение, а не берётся
готовым.

### 14.1. Коррекция «плоских треугольников» (flat triangles)

**Проблема.** Треугольник с тремя вершинами на одном уровне (один контур / равный z) —
«плоский». Через него нельзя провести сечение (нет пересечения плоскости грани с
горизонталью — вырождение, тот же класс, что wall-face с нулевой плановой площадью, §10.4).
Порождает ложные «террасы»/плато на поверхности и тупики стока.

**Метод (Ware 1998).** Детектировать плоские грани; устранять **edge-swap'ом** общей
диагонали пары граней так, чтобы результат вводил вершину другого уровня. Где swap не
помогает (замкнутый плоский «карман») — кандидат на вставку вершины (§9 / задача 040).

**TIN-реализация в leadline.** Машинерия уже есть: точный `inCircle` (Делоне-swap) +
ветка вырожденных граней (§10.4). `flat` = три целочисленных z равны (точное сравнение, не
epsilon). Swap легален только если НЕ на constrained-ребре, НЕ через wall (барьер смежности
DCEL), оригиналы immutable, bracket держится.

**Источники.**
- Ware, J.M. (1998). A procedure for automatically correcting invalid flat triangles
  occurring in triangulated contour data. *Computers & Geosciences* 24(2):141–150.
  DOI:10.1016/S0098-3004(97)00088-5. (verified — название/журнал/том/страницы)
- (смежное) Eliminating contour line artefacts by using constrained edges.
  *Computers & Geosciences* (2009). https://www.sciencedirect.com/science/article/abs/pii/S0098300409001587
  (**автор/DOI — сверить**, стоп-флаг §13.15)
- §10.4 (Edelsbrunner–Mücke 1990, Simulation of Simplicity) — дисциплина вырождений.

**Clean-room / подводные камни.** Метод публичный, с DOI (Ware 1998). Порог равенства z —
целочисленный (z на сетке), не epsilon. Swap не рвёт стену и constrained-ребро. TIN-only:
всё по DCEL/half-edge.

### 14.2. Детект банок/ям по замкнутому контуру (геоморфометрический экстремум)

**Факт (картография/геоморфометрия).** Замкнутый контур (или огибающий точку) маркирует
локальный экстремум: без бергштрихов — поднятие (банка/вершина), с бергштрихами внутрь —
впадина (яма). Точечные элементы рельефа (peak/pit/pass/channel/ridge/planar)
классифицируются по локальной форме поверхности (Wood 1996) — признак, **независимый** от
знаковой кривизны.

**TIN-реализация.** Два подтверждающих друг друга признака: (1) знаковая `planCurvatureAt`
(kc>0 банка / kc<0 яма, §3) — уже есть; (2) топология изобат: замкнутая петля + знак
охватываемых соундингов относительно уровня кольца. Согласны → принять; расходятся → не
трогать. Амплитуда подъёма/прогиба — **только из соундингов внутри петли** (измерение);
нет соундингов → геометрический фолбэк с низким confidence или наив. Bracket-кламп,
originals-exact.

**Источники.**
- Wood, J. (1996). The Geomorphological Characterisation of Digital Elevation Models. PhD
  thesis, Univ. of Leicester. (verified — классификация peak/pit/pass/channel/ridge/planar
  по локальной квадрике; open access)
- USGS Topographic Map Symbols — правило замкнутого контура и depression hachures.
  (verified — учебная картография)
- §3 (знаковая кривизна, Peckham 2011) — второй независимый признак.

**Clean-room / подводные камни.** Детекция экстремума — публичная (Wood 1996 + правило
замкнутого контура / depression hachures). Узкие треугольники у подножия банки лечит 14.1
(flat/swap). Амплитуда — измерение по соундингам, не выдумка; нет соундингов → низкий
confidence / наив.

### 14.3. Coons patch как интерполянт на гранях (гипотеза против P1)

**Метод.** Bilinearly-blended / transfinite Coons patch: поверхность по четырём граничным
кривым через булеву сумму (Coons 1967; Farin 2002, §9.5). **Интерполирующий** по границе
(не размывает её) — отличие от аппроксимирующих kernel-mean/MLS, которым наив выиграл
(DECISIONS 2026-06-20).

**Статус — ОТКРЫТАЯ ГИПОТЕЗА, не данность.** P1 на Делоне-TIN почти оптимален. Coons —
другой класс (трансфинитный, интерполирующий), поэтому достоин **отдельного контролируемого
теста** против P1, но без обещаний. Любой исход — результат.

**Triangle vs quad (загвоздка).** Классический Coons требует 4-сторонний патч; у нас
триангуляция. Два пути: (а) треугольный Coons (Side-Vertex/Side-Side операторы, PLOS One
2020); (б) собрать quad из пары смежных граней. Соседние патчи обязаны согласовываться на
общем шве (C0/C1), иначе виден излом — см. §3 (непрерывность) и задачу 055.

**Источники.**
- Coons, S.A. (1967). Surfaces for Computer-Aided Design of Space Forms. MIT Project MAC,
  MAC-TR-41. (verified — первоисточник)
- Farin, G. (2002). Curves and Surfaces for CAGD, 5th ed. Morgan Kaufmann. (verified — уже
  в §9; bilinearly-blended Coons)
- C1 triangular Coons surface construction … Side-Side/Side-Vertex operators. *PLOS One*
  (2020). DOI:10.1371/journal.pone.0231617. (verified — CC-BY, открытый; треугольный вариант)

**Clean-room / подводные камни.** Coons — public-domain классика CAGD, патентно чист;
реализовать по формуле. Критерий «где патч безопасен» — собственный публичный (min-angle /
aspect ratio качества грани), без источника не выдавать за метод (стоп-флаг §13.16). Bracket,
originals-exact, на линейных данных Coons == P1.

### 14.4. Сглаживание контуров / «нет острых углов» — ОТЛОЖЕНО (BRIEF §8.3)

**Факт.** Природный рельеф не даёт острых углов; угловатость изобат — артефакт
дискретизации/линейной интерполяции. Лечится сплайн-сглаживанием/генерализацией контуров
(B-сплайны для изобат — классика).

**Статус — ПОСТ-v1.** «Hydrographer's look», вынесенный из scope v1 (BRIEF §8.3, CLAUDE.md).
Источник зафиксирован здесь, чтобы при выходе за v1 метод уже лежал; задача 044 заведена
**припаркованной**.

**Источники.**
- Simplification of contour lines, based on axial splines, with high-quality results.
  *Int. J. Geographical Information Science* (2023). DOI:10.1080/13658816.2023.2193969. (verified)
- (классика) B-сплайн-моделирование изобат / cartographic generalization;
  locally-adjusted curve approximation (JOSIS) — обзорно.

**Clean-room / подводные камни.** Сглаживаем **только выходные** синтетические изобаты;
исходные вершины immutable, bracket держится (сглаженная 12-м линия не покидает [10,15]).
Чрезмерное сглаживание убивает узкие русла/гребни — баланс, поэтому косметика и пост-v1.
