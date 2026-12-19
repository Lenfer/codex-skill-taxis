# TX-063 / TX-051 · временная интеграционная проверка

## Исходники

Только `/private/tmp/tx063-051-preflight`; реальные исходники, карточки, память, индекс и Git не изменены. Проверены исходные SHA 13/13 из `/private/tmp/tx063-050-preflight/preview-resolved-final.sha256` и 7/7 из принятого к рассмотрению `ergasis/TX-051/files.sha256`, HEAD рабочего кандидата 3f265fe291ad73ea492c48ef92c1e3081b87c100. Скопирован проверенный временный root+050 из прежнего preflight. Три изменённых файла объединены относительно точного TX050 base, четыре новых скопированы без изменений.

- Main.qml: объединение потребовало сохранить TX049 focus fallback, доступность и визуальное выделение фокуса boardHeading внутри общего WorkspaceSummary TX051. Board получает focus через alias heading, только Board сохраняет activeFocusOnTab; Table использует ту же типографику/разметку, как в точной TX051. Detached taskRows, проектная изоляция, wheel fallback и D050 не менялись.
- desktop_smoke.cpp: объединены параметры и dispatch для --workspace-headers с прежними board read/planning/scroll, проектами и shell.
- test_desktop.py: автоматическое объединение без конфликтов, все прежние тестовые группы и новая workspace headers. Остальные четыре файла точные SHA кандидата.

`preview-051.patch` — дифф семи файлов от временного root+050; `preview-051.sha256` — SHA результата. Это предпросмотр, применять по смыслу после фактической интеграции TX052–053, сверяя актуальный итоговый source.

## Результаты

- Свежая Release сборка приложения и CLI (config.log, build.log), smoke (config-smoke.log, build-smoke.log) exit 0.
- **Cocoa native** TX051 (native-headers.log) PASS exit 0. 7/1/0/2 active, completed, query+Due, внешние изменения и новая задача; размеры 1360/1024/810, одинаковые заголовки, линии и правые команды, неизменная геометрия D050 underlay, keyboard focus. Native снимки `shots/native-headers`; визуально сверены Board/Table 810, счётчики/шапки без наложения. 
- **Cocoa native** строгий TX044 200-task (native-scroll.log) PASS exit 0. Сохранён wheel fallback, независимые якоря, drawer, скрытые и пустые колонки, immediate selection. Native lock освобождён.
- Offscreen TX050 shell (shell.log) PASS exit 0: Board/Table, Due, pins, discard, D050 modal/focus, Tab trap, wheel.
- Offscreen TX049 planning (planning.log) PASS exit 0: gestures / atomic backend, 25 пар; empty Planned / last Backlog / hidden pinned draft. Точный focus fallback `boardHeading` PASS.
- Offscreen TX049 scrolled drag anchors (drag-anchors.log) PASS exit 0.

## Стресс

Отдельный test-only runner `stress_bounded.py` копирует точную TX051 fixture и изменяет только timeout с 360/120 на 120 с. Реальные 10 000 YAML — 9 999 active плюс одна completed. Offscreen ограниченный 120-секундный прогон **PASS exit 0 за 41,68 с** (37,56 с user / 2,54 с sys, max RSS 550 354 944 байта). `stress.log`: строгая проверка счётчика 9999 active и геометрии Board/Table на 1360/1024/810, шесть кадров `shots/stress`. На двух визуально сверенных кадрах 810 px текст 9999 active и названия не наложены на команды; 9994 Backlog также помещается. Это закрывает ограничение standalone TX051 stress на объединённом временном исходнике. Отдельное существенное ускорение не включается в scope. `Project::blockingReasons` в проектной модели всё ещё обходит все задачи; TX066 detached snapshot уменьшил повторные вызовы, однако сам расчёт `workspace.tasks()` остаётся квадратичным по числу карточек без зависимостей.

## Ограничение

Это временный кандидат, не реальная ветка и не окончательная приёмка TX051 или TX063. Native release smoke будущей полной ветки остаётся необходимым; дальнейшие TX052–053 затронут часть тех же функций. Проектные regression groups проверены ранее на исходном root+050, актуальная интеграция не меняет эти функции.
