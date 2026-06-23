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

## План (2026-06-23, агент 062)
Сначала ОЦЕНИ src/geomorph/curvature.{h,cpp} + curvature_test (есть тест bank_membership_singlescale_does_
not_localize — single-scale не локализует банку). ОТКРЫТО: multiscale fuzzy membership — банка/гребень как
нечёткая принадлежность по НЕСКОЛЬКИМ масштабам кривизны (агрегировать знак/величину κ на разных радиусах
сглаживания), чтобы локализовать там, где single-scale размазывает. Реализуй в curvature.{h,cpp} (или
рядом), с публичным источником (multiscale curvature / fuzzy landform classification — Wood 1996 / Fisher-
Wood-Cheng 2004 fuzzy membership; найди и процитируй). Тест: multiscale membership локализует банку точнее
single-scale (на аналитике с банкой — пик membership на банке, низкая вне); детерминизм. Гейт tools/
membership_gate.cpp (стаб, в CMake): membership-поле на аналитике. Скептик 2-3 точки. Любой исход — результат
(если не лучше single-scale — честно). МОЖНО: src/geomorph/curvature.{h,cpp}, tests/curvature_test.cpp,
tools/membership_gate.cpp, tools/plot_membership.py, gates/. НЕЛЬЗЯ: CMake/JOURNEY/DECISIONS/ядро, коммит.


## ✅ Завершено (2026-06-23)
bankMembershipAt — multiscale fuzzy (k-ring 1/2/3, Wood 1996/Fisher-Wood-Cheng 2004). Локализует лучше single-scale (348 vs 413м), но не изолирует (плечи горят) — уточнение к 042. Гейт 062_membership_multiscale.
