Ты — исполнитель замера проекта leadline. Это КОРОТКАЯ задача с фиксированным списком прогонов, а не открытое исследование. Код не пишешь. Вопросов автору не задаёшь: всё нужное — в этом файле.

## Вопрос (пункт 1 тикета #235)
Помогает ли опция `--sched-slope-corridor-cap` (ограничение наклона нормали на QP-релаксаторе, #227) на двух замороженных участках #216 и на рентгене продукта? И как она сочетается с `--sched-slope-target-mode 1` (гармоническое среднее вместо более крутой стороны, #232)?

## Где работать
- Worktree уже создан: /home/localadm/projects/leadline/.worktrees/glm-235, ветка glm/235-qp-cap. Работаешь только в нём. Пушишь только эту ветку: без force, без PR, не в master.
- Не трогай основной клон /home/localadm/projects/leadline и другие .worktrees/*.
- Твой каталог: backlog/glm/235/. Данные: /home/localadm/projects/leadline/data-local/crossband_typed_194 (обозначено ниже как $D).
- Не правь src/, tests/, DECISIONS.md, STATUS.md, TIMELOG.md, тикеты, docs/. Если что-то не работает без правки кода — запиши это в REPORT.md и бери следующую строку.

## Экономия токенов (обязательно)
- Каждый тяжёлый бинарь запускай только через `bash backlog/glm/235/run_capped.sh -n <имя> -- <команда>`. Вывод уходит в backlog/glm/235/runs/<имя>.out и .log.
- Логи целиком НЕ читай. Только `tail -n 20` или `grep` по нужным ключам (`clamp`, `recon_br`, `recon_un`, `turn`, `unexc50`, `maxUnexc10`, `closed_loops`, `dangling_interior_ends`, `isobath_on_land`).
- Сборку пиши только в лог. Чтобы проверить, что она прошла, читай последние 5 строк.
- Не исследуй код и не читай большие файлы. Нужно только то, что ниже.

## Шаг 0. Сборка (один раз)
```
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON > backlog/glm/235/build.log 2>&1
cmake --build build/release -j2 --target crossband_bench iso_quality leadline >> backlog/glm/235/build.log 2>&1; tail -n 5 backlog/glm/235/build.log
```
Перед каждой пачкой: `free -g`. Если доступно меньше 6 ГБ — подожди. Одновременно не больше одной тяжёлой задачи.

## Шаг 1. Матрица (ровно эти прогоны, ничего сверх)
Общая часть QP: `QP="--variant canonical --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp"`.
Варианты V: `def` = без добавок; `cap` = `--sched-slope-corridor-cap`; `harm` = `--sched-slope-target-mode 1`; `both` = оба флага.

A. GR4APP12, скрытая изобата 100 м (with answer), для каждого V:
`./build/release/crossband_bench --coarse $D/GR4APP12.chart --truth $D/GR4APP12.chart --holdout 100 --sample-step 25 --densify-max-depth 0 $QP --sched-budget 32768 --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --plot-center 30807.4357 36365.4212 <V>`
затем `iso_quality --chart $D/GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42 plot` так, как это сделано в backlog/glm/216/LEDGER.md (прочитай там только раздел «Commands used», строки 8–26).

B. JP44MONC → JP54MONC, скрытая изобата 10 м (with answer), для каждого V:
`./build/release/crossband_bench --coarse $D/JP44MONC.chart --truth $D/JP54MONC.chart --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 --sched-need-gain 10 $QP <V>`
затем `iso_quality --chart $D/JP44MONC.chart --holdout 10 --bbox 7136.15,7839.27,15136.15,15839.27 --loops plot`.
(Для этих флагов эта пара уже потрачена: её не используют как слепого судью. Других пар из corpus/holdout.txt не трогай.)

C. Рентген продукта, только V = def и cap, на GR4APP12 и AU439145:
`./build/release/leadline densify $D/<chart>.chart backlog/glm/235/runs/<chart>_<V>.iso 1.0 50 --surface canonical --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp <V>`
затем `./build/release/iso_quality --iso backlog/glm/235/runs/<chart>_<V>.iso --chart $D/<chart>.chart --worst 3`.

Итого 8 + 8 + 4 прогона. Если прогон упал или превысил таймаут — запиши код выхода и иди дальше. Не повторяй прогон больше одного раза.

Ориентиры (из прошлых замеров, должны воспроизвестись для `def`): GR4APP12 — bracket-clamp 4895, recon_br mean 93.264 м; с `cap` — 3625 и 94.079 м. Таблица #216: GR4 unexc50 = 2, maxUnexc10 = 62.35°; JP44 unexc50 = 4, maxUnexc10 = 180°, closed loops 0. Если `def` не воспроизводится — запиши расхождение в REPORT.md как главный факт и продолжай.

## Шаг 2. Отчёт
Создай backlog/glm/235/REPORT.md (на английском, не больше ~80 строк):
1. Три таблицы (A, B, C). Столбцы A и B: V, bracket-clamp events, recon_br mean / p95, recon_un mean, hidden turn (truth), unexc50, maxUnexc10, closed loops. Столбцы C: V, unexcused breaks, closed loops, unsupported, level marks, dangling_interior_ends, isobath_on_land, clamp events.
2. Вердикт по каждому V относительно `def` по заранее заданному правилу. «Лучше», если одновременно: unexc50 и maxUnexc10 не хуже, clamp events меньше, closed loops не больше, инварианты равны 0, recon_br mean хуже не больше чем на 2 %. Иначе — «не лучше» с указанием, какое условие нарушено. Это вывод по одному прогону, а не серия: так и напиши.
3. Список того, что не получилось, с кодами выхода.
4. Одна строка: что предлагаешь для #235 дальше. Делать это не нужно.

## Шаг 3. Конец
`git add backlog/glm/235/REPORT.md backlog/glm/235/PROMPT.md backlog/glm/235/run_capped.sh` (НЕ `git add -A`, runs/ не коммитить), `git commit`, `git push origin glm/235-qp-cap`. Потом короткий отчёт в чат по-русски: SHA, по одной строке вердикта на V, путь к отчёту. После этого — стоп. Новых вопросов не придумывай, очередь не веди.

Лимит: 3 часа от старта. Если время вышло — допиши REPORT.md с тем, что есть, закоммить и остановись.
При перезапуске: если REPORT.md уже есть — дописывай недостающие строки, сделанные прогоны (есть runs/<имя>.out без .status) не повторяй.
