# TX-063 / TX-053 · окончательный временный предпросмотр дерева

## Источник и контроль объёма

Только `/private/tmp/tx063-053-preflight`; рабочие Git-ветки, индекс, карточки, память, установленное приложение не менялись. Проверены предыдущий предпросмотр TX052 (7/7 SHA) и точный TX053 (8/8 SHA из `ergasis/TX-053/files.sha256`, HEAD кандидата `ed56fa5773f16d706410ba8d2b124a500556171d`). Скопирован предыдущий проверенный source. Изменённые общие файлы объединены относительно точного базиса TX053; четыре новых файла скопированы.

- Main.qml: сохранён shared MarkAllRead из TX053, но источником enable служит detached `window.taskRows` из TX066 вместо повторного обращения к `workspace.tasks`. Сохранены все D050 guards/focus/overlay, TX044 anchors/wheel, TX049 drag and goal, TX045/046/047 sidebar scope, TX051 common headings, TX052 geometry and view context. Остальной TX053 Flow/tooltip/button/focus код объединён автоматически.
- desktop_smoke.cpp: все старые Board read/planning/scroll, gallery, headers, TX052 modes сохранены, добавлены Table read/restart с изоляцией settings. test_desktop.py автоматически свёл все тестовые группы. workspace_headers.hpp точно соответствует кандидату.
- Вторая независимая часть, только тесты: `strict-geometry-tests.patch`. Ранее Goldfish-reviewed waitForStableTile применён с текущей D050 modal-underlay предпосылкой. Стабилизируются фактически отрисованные кадры; точные прежние проверки видимости, цвет, clipping, wrap и overlapping остаются. Две проверки высоты normal/expanded D050 в workspace_shell.hpp и одна legacy smoke проверяют фактическую высоту scene, сохраняя строгую ширину, координаты, y=0 и host modality. Обоснование 1360×850 → scene 840 и 1024×850 → scene 840 зафиксировано в предыдущем `/private/tmp/tx063-052-preflight/report.md` и `diagnostic-shell.patch`. На 810×550 scene 550.
- Третья независимая часть, только тесты: `cross-action-fixture.patch`. Точный TX053 fixture дополнительно связывает production `bindDockBadge` и проверяет рабочие Workspace projects(), sidebar QML badges, суммарный count и фактический Cocoa NSDockTile.badgeLabel. Доказаны 0/1/1 → 0/0/0 → 2/1/3 → 0/1/1 → 3/1/4 → 0/1/1 (primary/other/total). Существующие проверки completed и сохранения других проектов сохранены. Никаких production или persistence изменений.

## Патчи и карты

- `preview-053-exact-merge.patch`, `preview-053-exact-merge.sha256`: восемь файлов после только объединения TX053 от точного прошлого временного TX052, до тестовых дополнений.
- `strict-geometry-tests.patch`: последовательный дифф только тестов (desktop_smoke.cpp, workspace_shell.hpp).
- `cross-action-fixture.patch`: отдельный тестовый дифф (desktop_smoke.cpp, workspace_table_read.hpp).
- `preview-053-final.patch`, `preview-053-final.sha256`: полный девятифайловый diff итогового temp source от TX052, содержит объединение и оба тестовых дополнения. Это точный кандидат последующей нативной проверки, утверждать и переносить тестовые изменения отдельно по решению владельца.
- Предыдущие `/private/tmp/tx063-050-preflight/preview-resolution-final.patch`, `/private/tmp/tx063-051-preflight/preview-051.patch`, `/private/tmp/tx063-052-preflight/preview-052.patch` содержат решения конфликтов предыдущих ступеней. Финальная временная исходная папка `source/` включает их вместе с остальными материалами. Реальному merge нужно сопоставить актуальную ветку и отдельно проверить scope.

## Результаты

- Новая Release сборка приложения, CLI и smoke — exit 0 (`config.log`, `build.log`).
- Точный новый TX053 плюс cross-action fixture на Cocoa — exit 0 (`native-tx053.log`). Реальные 40 строк, 2 проекта с одинаковыми ID, скрытые события, полностью пустая Due выборка, keyboard scope/focus, 48 циклов Tab/Shift-Tab в модалке, ошибка записи и rollback, retry, сохранение viewport/selected ID, new event, Board parity, отдельный process restart. Dock проверен реальной production привязкой и чтением Cocoa label. Все 6 aggregate проверок PASS. Визуально проверен `shots/scoped/table-read-enabled-810.png`, три команды помещаются, два проектных бейджа, Changes и Due не пересекаются.
- Полный single-candidate native Cocoa regression `python3 -B source/src/ergasis/tests/test_desktop.py build/ergasis-smoke shots/full` — **exit 0, 37 PASS строк**, включая шесть cross-action aggregate проверок. Прошли все legacy и read/restart, проектные TX045–047 (native Dock, ошибка/откат, черновики и process restart), обе строгие links-preview группы, TX044/049 native scroll/drag/планирование/25 пар, TX050 полноценный modal (strict scene geometry, keyboard focus, Tab trap и wheel), TX051, TX052 (реальные события, synthetic 99 999), TX053 (повтор всего нового поведения и cross-action), gallery 0/1/2/3/12, TX018 read-only/report/Markdown/approval. Единственный полный прогон выполнен на одной свежей сборке, без пересборки, смены исходников, offscreen fallback или пропуска групп. Лог `full-native.log`, 120 файлов evidence в `shots/full/`.
- Повторный контроль итоговой девятифайловой SHA-карты после тестов 9/9 OK. Native GUI освобождён.
- Ранее пройденный интегрированный 10 000 YAML стресс не запускался повторно (`/private/tmp/tx063-051-preflight/report.md`, 9999 active за 41,68 с). Это добавочная историческая проверка, а не утверждение, что TX053 полный стресс заново исполнен.

## Ограничение

Финальный временный исходник включает две явно обозначенные тестовые правки. Они должны быть учтены в финальном независимом EGM/Goldfish ревью и решении владельца при реальном вливании дерева. Full PASS относится к указанному source и его SHA, с актуальными строгими тестовыми предпосылками. Реальной ветки, коммита или релиза агент не создавал. Полный прогон реального конечного кандидата после разрешения конфликтов и сверки реализаций с исходником остаётся обязанностью root.
