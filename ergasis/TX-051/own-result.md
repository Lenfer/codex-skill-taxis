# TX-051 · общая шапка Board/Table

Кандидат `codex/feature/TX-051` от `3f265fe291ad73ea492c48ef92c1e3081b87c100`, worktree `/Users/lenfer/.codex/worktrees/tx051/codex-skill-taxis`. Собственная реализация TX-051 готова к приёмке перед TX-052/053. Индекс пуст, коммит не создавался.

## Реализация и дизайн

- Принятые 12 редактируемых экранов D051–053 и обновлённая D050 модальность. [Исходные экраны и точные ID Penpot](/Users/lenfer/.codex/worktrees/tx051/codex-skill-taxis/design/ergasis-tx051.md). Goldfish согласовал EGM до правки и проверил production diff: `/private/tmp/tx051-goldfish.md` LGTM.
- Обе шапки используют один WorkspaceSummary с JetBrains Mono 20, Golos Text 12, промежутком 9 px; одинаковые поля 16 px, разделитель y88 и 12 px до содержимого. Правые команды имеют прежние размеры и выравнивание по правой границе. Board сохраняет Mark, Table сохраняет Due и Open tasks.
- Счётчик active общий и независим от Due; completed включены в строки Table и при поиске. Search показывает Results; Table учитывает Due, Board не учитывает фильтр Table. При открытии D050 подложка сохраняет размеры, положение, доступность подложки заблокирована. TX052 Changes и TX053 Table Mark остаются дочерними задачами.

## Техническая приёмка

- Изолированная сборка `cmake --build /private/tmp/tx051-build -j 5` PASS; Graphify 505 nodes / 1880 edges после правок, `/private/tmp/tx051-graph-final.log`.
- Native Qt, `python3 src/ergasis/tests/test_workspace_headers.py /private/tmp/tx051-build/ergasis-smoke /private/tmp/tx051-native-final` PASS: 7 active / 8 rows, 1 и 0 после внешних завершений, 1 после возврата, 2 после записи нового файла и индекса, пустой проект и возврат, поиск + Due с Completed, 0 Results, 1360/1024/810, точные координаты и гарнитуры, D050 underlay без сдвига, Tab/Shift+Tab от Due к Open tasks. `/private/tmp/tx051-native-final.log`.
- Native Qt, `python3 src/ergasis/tests/test_workspace_shell.py /private/tmp/tx051-build/ergasis-smoke /private/tmp/tx051-shell-native` PASS: полный прежний TX050 targeted набор, включая Due и стабильность сортировки, явные pins, discard guard, три размера, Board viewport/offsets, modal focus trap, отсутствие click-through, scroll и shortcut. `/private/tmp/tx051-shell-native.log`.
- Нативные кадры визуально проверены в размерах 1360/1024/810 и при пустом проекте; геометрические проверки соответствуют принятой D051. Стресс 9 999 active отдельно проверялся Penpot, production-прогон с 10 000 реальными YAML завершён досрочно после примерно двух минут при 100% CPU без кадров (предел запуска 360 с; прерван только собственный изолированный дочерний процесс). `/private/tmp/tx051-stress.log`. В базе TX050 исходный `Project::blockingReasons` обходит все задачи для каждой записи, ускорение TX066 находится в другом принятом блоке и ещё не объединено в эту ветку. Это ограничение проверки производительности; 9 999 active остаётся проверенным на принятом редактируемом Penpot, точный native большой набор нужно повторить на объединённой ветке.
- Новый набор включён в общий desktop smoke после `test_workspace_shell.py`. Два файла Python проверены через `ast.parse`; полный интеграционный desktop smoke остаётся на объединённом SHA.

## Точные файлы и кадры

Семь файлов (3 изменённых, 4 новых), `/private/tmp/tx051-review/{manifest.json,files.sha256,candidate.patch}`. SHA-256 patch `fe42bd991f7cd12fc190c085cb135332e1f48c5aa863055f7e8edbeccab858fb`. `git diff --check`, `git apply --reverse --check` PASS; индекс пуст.

- `/private/tmp/tx051-native-final/board-header-1360.png`, `/private/tmp/tx051-native-final/table-header-1360.png` (7 active).
- `/private/tmp/tx051-native-final/{board,table}-header-{1024,810}.png` (адаптация).
- `/private/tmp/tx051-native-final/{board,table}-header-empty.png` (0 active).
- `/private/tmp/tx051-native-final/table-modal-header-{1360,1024,810}.png` (D050).

TX-052 и затем TX-053 строятся от принятой TX-051. Слияние итогового TX-051 в TX-050 — после отдельно принятых детей. Полный проверочный прогон D050/TX044/TX049/TX045–047 на объединённом SHA обязателен. Никаких production изменений вне собственной шапки.
