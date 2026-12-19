# TX-044 · Нативная техническая проверка

Worktree `/Users/lenfer/.codex/worktrees/tx044/codex-skill-taxis`, ветка `codex/bug/TX-044`, база `b2a8283c93dd185d59f5c2a3c057308f73311352`.

Спецификация `docs/designs/ergasis-tx044.md`, компонент `src/ergasis/BoardLaneList.qml`, привязка `Main.qml`, сборка `CMakeLists.txt`, нативные сценарии `tests/board_scroll.hpp`, `tests/board_scroll_edges.hpp`, `tests/test_board_scroll.py`, входы и штатный runner `tests/desktop_smoke.cpp`, `tests/test_desktop.py`.

## Проверка до и после

- Goldfish спецификации и повторная проверка: `/private/tmp/tx044-goldfish.md` и переписанная спецификация. Goldfish реализации и повторная проверка P1: `/private/tmp/tx044-code-review.md`.
- Независимая прокрутка, якорь ID+смещение, узкий и широкий режим, реальные QWheelEvent и мышь scrollbar, скрытые колонки, изменение ширины, возврат из Table и Search, обновление/перенос задачи, нижняя граница и независимость проектов: `/private/tmp/tx044-final-frame.log`.
- Прежняя версия без синхронного снимка: `/private/tmp/tx044-before-fix.log`, воспроизведено SC-011 / -112 вместо нового SC-001 / 0. После исправления оба P1 отдельно прошли `/private/tmp/tx044-edge-after-review.log`, скрытый новый SC-161 / 0 и видимый SC-081 / 0.
- Сборка CMake `ergasis-smoke`, `ergasis`, `ergasis-cli` на том же источнике успешна. Логи `/private/tmp/tx044-build-timer.log`, `/private/tmp/tx044-cli-build.log`. Использованы локальные Qt SDK и yaml SDK из `_work/ergasis-qt-probe`, `QT_QPA_PLATFORM=offscreen`, `QT_QUICK_BACKEND=software`. Qt scanner внутри sandbox сообщил несовместимый CPU feature `neon`; запуск сборки вне sandbox штатно разрешён и успешен.
- `board-read` (badge, пять колонок, поиск, split, mouse, history, клавиатура), `board-restart` (изоляция проекта), `links-preview`, `testTileModes` прошли после последнего изменения производства. Выходные кадры `/private/tmp/tx044-final-regress-shots`.
- Общий desktop smoke `test_desktop.run()` с собранным CLI прошёл. Покрыты split widths, project isolation, Board/Table/Timeline, Search, старый YAML и файлы, tabs, field merge, review, change sets. Кадры `/private/tmp/tx044-full-smoke-shots`.
- Нативные итоговые кадры `/private/tmp/tx044-shots/scroll-full.png`, `scroll-split.png`, `scroll-return.png`, `scroll-bottom.png`; full/split просмотрены вручную, компоновка прежняя, независимые частично видимые верхние плитки. Оригинал Penpot 10.11 проверен родительским исполнителем.
- Graphify запущен через существующий venv Python, до/после: `/private/tmp/tx044-graph/before/graphify-out/graph.json`, `/private/tmp/tx044-graph/after/graphify-out/graph.json`; 410/1653 и 437/1746 nodes/edges. Этот extractor не выделяет QML, поэтому привязки QML и CMake сверены с исходниками. `git diff --check` успешен. Новые файлы кода 190, 199, 51, 45 строк; существующие крупные файлы изменены локально.

## Ограничения покрытия

Нативный тест запускается под Qt offscreen на macOS. Физический тачпад, Windows/Linux в этом worktree отдельно не запускались. Клавиатура и pinned tabs покрыты существующими desktop-сценариями, однако их взаимодействие именно с длинными независимыми колонками отдельно не проверено. Проверка изменений модели вызывает Workspace.refresh напрямую, а watcher входит в существующие сценарии. Удаление одной отдельной верхней плитки заменено покрывающим путь fallback переносом в другой статус и опустошением/повторным заполнением; отдельная кнопка счётчика перехода колонок не использовалась (реальные стрелки использованы). Последнее изменение вторичного тестового проекта уменьшает его с 200 задач до 15, оставляя совпадающие ID, включая прежнее SC-036, и достаточный диапазон прокрутки; последний длительный прогон выполнен с большим проектом. Коммитов нет.
