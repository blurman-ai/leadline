# GLOSSARY

Один термин — одно определение в своих словах + один публичный источник. Без проприетарных
определений (clean-room, CLAUDE.md §1). Расширяется по мере появления новых понятий.

## Домен (гидрография)

- **Изобата / depth contour** — линия равной глубины на карте. *IHO S-4; S-32 (Hydrographic Dictionary).*
- **Соундинг / sounding** — отдельный промер глубины в точке. *IHO S-57 / S-101.*
- **DEPARE (depth area)** — полигон области глубин с диапазоном min/max (напр. 10–20 м). *IHO S-57 object catalogue.*
- **UKC (under-keel clearance)** — запас глубины под килём: глубина − осадка − маргин. *IHO S-4.*
- **Safe-side / shoal bias** — ошибки должны «ошибаться в мелкую сторону». *IHO S-4.* (В leadline
  синтетическая глубина всегда помечена advisory, не trustworthy nav depth — BRIEF §0.5.)
- **S-57 / ENC** — векторный формат электронных навигационных карт. *IHO S-57 ed.3.1 (public spec).*
- **COMF / SOMF** — множители кодирования координат/соундингов в S-57 (квантизация на целочисленную сетку). *IHO S-57 ed.3.1.*

## Геометрия

- **Delaunay / CDT (constrained Delaunay triangulation)** — триангуляция, уважающая заданные рёбра-ограничения. *Shewchuk; de Berg et al., Computational Geometry.*
- **Constrained edge / break-edge** — ребро, которое триангуляция обязана сохранить (контур, берег, стена).
- **DCEL / half-edge** — топология с полурёбрами для обхода соседства граней/вершин. *de Berg et al.*
- **Exact geometric predicates** — точный знак orient2d/incircle (целые/адаптивная арифметика), без double. *Shewchuk 1997; Kettner et al., Classroom Examples of Robustness Problems.*
- **Coons patch** — гладкая интерполяция поверхности по граничным кривым. *Farin, CAGD (классика 1960-х).*
- **TIN contouring** — извлечение изолиний прямо по треугольной сети (не по растру).

## Геоморфология над TIN

- **Per-face gradient / slope** — наклон, вычисленный на грани TIN.
- **Flow direction (D8 / D-infinity)** — направление стока; адаптируется к триангуляции, не к растру. *O'Callaghan & Mark 1984 (D8); Tarboton 1997 (D-inf).*
- **Thalweg / channel** — линия дна канала (минимум поперёк потока).
- **Curvature morphometry** — выделение хребтов/банок по кривизне поверхности. *Wood 1996 (morphometry thesis).*
- **Drainage enforcement** — «прожиг» тальвегов для связности стока. *Hutchinson ANUDEM (по публичному описанию).*

## Проект

- **Sparse-source trick** — из плотного DTM извлечь грубые контуры + редкие соундинги (это ВХОД), плотный DTM отложить как ground truth. *BRIEF §4.*
- **Gate / визуальный гейт** — обязательная картинка-результат стадии; без неё стадия не закрыта. *BRIEF §6.*
- **Confidence field** — поле доверия на ячейку: высоко у constraints, низко в широких зазорах. *BRIEF §0.5, §4.*
