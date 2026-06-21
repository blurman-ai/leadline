# 062 — Мульти-масштабная fuzzy-membership банки/ямы (research, на потом)

- Стадия: 4 (геоморфология), уточнённый детектор для [042](042_closed_contour_extremum_banks_pits.md)
- Модуль: GEOMORPH (curvature)
- Сложность: — (research; реализация по результату)
- Зависит от: 025 (plan-curvature), 042 (улики: плоский артефакт + видимый соундинг)
- Блокирует: — (улучшает локализацию; не блокирует evidence-anchored region-lift)

## Зачем (прочти первым)

Проверено на дне (JOURNEY 29): **single-scale plan-curvature НЕ локализует банку** — сильная kc рассыпана
по плечам канала/меандра, центроид далёк от банки на всех порогах (kc>1.5 → лишь 46% точек у банки). Это
ровно то, что Fisher-Wood-Cheng (2004) решают МУЛЬТИ-масштабом: реальный пик выпукл на ДИАПАЗОНЕ масштабов,
шум — нет. Эта задача — построить такой детектор как УТОЧНЕНИЕ (evidence-anchored путь работает и без него,
см. 042 C/D).

## Что изучить/сделать

- Кривизна (plan/profile + min/max) на НАБОРЕ масштабов окна (k-ring 1,2,3,… или сглаживание с разными σ).
- Per-vertex/per-face fuzzy-membership к {peak/pit/pass/ridge/channel/plane} по знакам кривизны на масштабах
  (Wood 1996 quadric; Fisher-Wood-Cheng 2004 — суммирование булевых принадлежностей в fuzzy).
- Критерий «банка» = высокая membership к peak, УСТОЙЧИВАЯ по масштабам.
- Проверка на дне: membership-центроид должен подойти к (300,660) (тест-аналог `bank_membership_*`,
  где single-scale провалился) — это и есть приёмка.

## Источники

- **Fisher, P.F., Wood, J., Cheng, T. (2004).** «Where is Helvellyn? Fuzziness of multi-scale landscape
  morphometry», *Trans. Inst. British Geographers* 29(1):106–128. (verified-поиск)
- **Wood, J. (1996).** PhD thesis, Univ. of Leicester — peak/pit/pass/ridge/channel/planar по квадрике.
- Lecours et al. (2016) — мульти-масштаб для морской геоморфометрии (042 §источники).

## Связи

- 042 C/D (region-lift): здесь — УТОЧНЁННЫЙ детектор; пока локализация по уликам (плоский артефакт + видимый
  соундинг B4). 061 (форма купола) — независимо.
- JOURNEY 29 (почему single-scale мало).
