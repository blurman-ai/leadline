# 091 — SPIKE: Hormann C1 slope-line reconstruction vs naive P1 (kill-criterion)

- Стадия: 3/4
- Модуль: INTERPOLATE
- Сложность: hard
- Зависит от: 092 (correspondence + slope-lines — даёт расстояние до обрамляющих контуров), 088 (gradient), 083, 087, 030
- Блокирует: —

## Цель

Единственный метод из всех трёх доков, который мы **не пробовали**. Hormann-Spinello-Schröder
интерполирует глубину **вдоль линии градиента** между двумя обрамляющими контурами по расстоянию до
каждого — это reconstruction-from-sparse-contours, а **не** steered-MLS / C1-макроэлемент, которые
проиграли P1 (030/043/063). Гипотеза 086: на генерализованном/разреженном входе геоморфология
окупается → именно там Hormann может выиграть. **Спайк с порогом отсечки**, не фича.

## Что сделать

- **СНАЧАЛА прочитать PDF Hormann-Spinello-Schröder (VMV 2003) целиком** — claim про singularities
  (ridge/valley/summit/pit/saddle) подтверждён только из абстракта. Не кодить до прочтения.
- `src/interpolate/hormann_sampler.{h,cpp}` (или спайк-ветка): сэмплер глубины вдоль линии градиента
  (088) — univariate Hermite по shortest-distance до двух обрамляющих контуров. Это **SAMPLER** (как
  `geomorphDepthAt`), не вставка геометрии: originals точны, предикаты не тронуты (C3). Если сэмпл
  становится вставленной вершиной — snap≤1 клетки (v2-relax) + bracket-clamp.
- **Рамка спайка с kill-criterion:** успех = ниже per-region RMSE на **генерализованном/разреженном**
  чарте (режим 086), мерять `error_metrics`. Проиграл как 030/043 → записать честный негатив в
  JOURNEY/DECISIONS и закрыть. Никакого «assumed win».
- **C5:** сэмплер эмитит confidence как `geomorphDepthAt`.

## Гейт + тест

- **Гейт (/view):** naive↔Hormann toggle на sparse-contour тайле (вписывается в абляцию 090).
- **Инвариант:** bracket держится, originals точны, RMSE-vs-truth записан **per-region** (не global —
  [[worst-case-not-average]]). Визуальный гейт: нет видимых ухудшений нигде.

## Публичные источники

- Hormann, Spinello & Schröder, **«C1-continuous Terrain Reconstruction from Sparse Contours»**, VMV
  2003, pp. 289-297 (public author PDF, Caltech authors library). Re-implementable clean-room.
- SSSC (Ardiansyah & Yokoyama 2002, DOI 10.1016/S0924-2716(02)00117-X) — растровый DEM, цитируем как
  lineage, **не реализуем** (C2).

## Заметки clean-room

Hormann — публичный метод (да). SSSC — растр, не берём (C2). Растр? Нет — сэмплер по TIN/контур-графу.
C3 — сэмплер, не предикат.

## НЕ делать

Не реализовывать SSSC. Не подавать как фичу до прохождения kill-criterion. Не вставлять Hormann-сэмплы
как вершины без snap≤1 + bracket.
