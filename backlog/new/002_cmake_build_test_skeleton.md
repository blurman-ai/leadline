# 002 — CMake + build/test skeleton

- Стадия: 0 (foundation)
- Модуль: BUILD
- Сложность: quick_win
- Зависит от: —
- Блокирует: 003, 004, 005, 006, 007, 008, 010

## Цель

Минимальная сборка C++20 на CMake (Ninja) с зелёным `ctest`, чтобы дальнейшие модули
и их тесты подключались одной строкой.

## Что сделать

- `CMakeLists.txt`: C++20, варнинги (`-Wall -Wextra`), цель Debug по умолчанию.
- Каркас: `src/` (библиотека `leadline_core` + бинарь), `tests/` на выбранном
  фреймворке (Catch2 v3 через FetchContent — записать в THIRD_PARTY).
- Один тривиальный тест (`2+2`) — зелёный, чтобы проверить связку `ctest`.
- Обновить раздел команд в CLAUDE.md, если фактические команды отличаются от ожидаемых.

## Acceptance (DoD)

- `cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug` — успех.
- `cd build/debug && ctest --output-on-failure` — 1/1 passed.
- Бинарь запускается (`--version` или аналог).

## Публичные источники

— (инфраструктура).

## Заметки clean-room

Только стандартные инструменты; зависимости — пермиссивные, без CGAL (CLAUDE.md §4).
