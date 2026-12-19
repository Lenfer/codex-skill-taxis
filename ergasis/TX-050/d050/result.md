# TX-050 — исправленная оболочка D050

Кандидат `codex/feature/TX-050` от `cdd13b421921a69cab21943579c1fe6fb09b3104` в выделенном worktree `/Users/lenfer/.codex/worktrees/tx050/codex-skill-taxis`. Коммиты и индекс не затронуты. Требуется собственная итоговая приёмка владельца. Реализация TX-051–053 остаётся отдельными дочерними задачами.

## Принятый дизайн и реализация

- Design / D050: 24 редактируемых экрана Penpot, 38 файлов поставки, 417/417 проверок. Точный ID страницы `aa4089db-8bf9-803a-8009-1e08c9d68f36`, ревизия 368. Историческая D059 сохранена, действующее решение D050 заменяет прежнюю геометрию панели.
- Board/Table с иконками 108×32, центрированный логотип и поиск слева, Due сортировка/фильтрация включая без срока и завершённые задачи. Обычная карточка заменяется следующей. Только закреплённая доступна в Open tasks, включая клавиатуру.
- Полноразмерная модальная панель справа от y=0. Точные x/width = 694/666 на 1360×850, 204/820 на 1024×850, 204/606 на 810×550. Подложка #101010 54%, явный Expand с x248 либо x0. Скрытая Board/Table сохраняет координаты прокрутки, размер, делегаты, фильтры. Мышь, колесо, клавиатура не взаимодействуют с подложкой.
- Завершённый левый клик по фону закрывает обычную карточку или прячет закреплённую. Правый клик, drag и прокрутка не закрывают карточку. TX040 сохранён: конфликт или черновик блокирует/подтверждает переход, вложенный popup имеет приоритет, IME откладывает переход с проверкой контекста. Клавиатура удерживает фокус в карточке, Ctrl/⌘K после guard возвращается к поиску.

## Техническая приёмка

- Изолированная Qt сборка успешна. Graphify 498 nodes/1859 edges (`/private/tmp/tx050-graph-d050.log`). Goldfish LGTM (`/private/tmp/tx050-d050-code-review.md`).
- D050 Penpot-поставка проверена `design/ergasis-tx050/penpot-final/verify.py` 417/417 с совпавшими SHA-256 всех 38 файлов.
- Точная production целевая проверка D050 native `/private/tmp/tx050-overlay-native.log`, offscreen `/private/tmp/tx050-overlay-shell4.log` PASS. Проверены размеры 1360/1024/810 и Expand/Collapse, привязка Board/Table, сохранность offsets/делегатов, Due, pinned draft Hide/recover, ordinary discard Cancel, nested date popup Escape/первый click-away, Tab и Backtab, wheel, right-click и drag, перекрытая вкладка без click-through и реальный shortcut.
- Native полный прогон `/private/tmp/tx050-overlay-full2.log` прошёл прежний CLI/native links backend, legacy workspace, Board badges, Board read, checkpoint restart, project isolation и tile tags. Остановился на старом links-preview, который кликал закрытый D050 фон после открытия карточки. Исправлена только фикстура: links выполняются в доступной Board, сохраняются проверки target, deleted target, размеры, клавиатура и скролл. Native точечный повтор `/private/tmp/tx050-overlay-links2.log` PASS, включая открытие popup вверх от нижней границы. Для последнего теста заполнены реальные теги предшествующей задачи, чтобы обычный viewport действительно помещал целевую кнопку у края.
- Gallery/report offscreen `/private/tmp/tx050-overlay-gallery-report2.log` PASS для 0/1/2/3/12 снимков, истории, валидации PNG, approval guard, TX018 read-only, Markdown, references, tampering, discussion, return and approval. Строгая геометрия учитывает существующую двухколоночную сетку review при 820 px. Единого финального native full прогона нет, целевые группы проверены по отдельности. Итог интегрированного релиза остаётся отдельным прогоном на объединённом SHA.

## Файлы и натурные кадры

- 51 файл (8 изменённых, 43 новых), `manifest.json`, `files.sha256`, точный binary patch в `/private/tmp/tx050-overlay-review/`. `git diff --check` и reverse apply check PASS, индекс пуст. SHA-256 patch `a7db744dfc286bacf912804517175bd5254514c3cce2c1558b01d475b26df761`.
- `/private/tmp/tx050-overlay-native/workspace-1360-overlay.png`, `workspace-1024-overlay.png`, `workspace-810-overlay.png` (Table).
- `/private/tmp/tx050-overlay-native/workspace-1360-board-overlay.png`, `workspace-1024-board-overlay.png`, `workspace-810-board-overlay.png` (Board).

## Последующие слияния

TX044 и TX049 затрагивают Main.qml: сохранить независимую прокрутку столбцов, связать BoardPlanningDrag с `!modalDrawer`, отменять начатый drag при открытии карточки. Board остаётся полноширинной подложкой при любой видимой карточке. TX045/046/047 затрагивают проектную область: preserve read checkpoints и guarded removal, включая Hide → contextual action → Open tasks восстановление. При интеграции оставить TX047 identity/dirty guards, а для D050 — запрет любых событий от underlying UI. TX051 header, TX052 Changes, TX053 mark-all Table требуют собственных веток. Корневой интеграционный тест объединённой версии обязателен.
