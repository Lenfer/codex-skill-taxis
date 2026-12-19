# TX-066 · Интеграция TX-044 и TX-049 — техническая приёмка кандидата

## База и принятые листовые задачи

- Родительская ветка codex/feature/TX-066; фактический HEAD c674897d42ea5b90d893564ba361d7cb46d5fef9.
- Merge принятого TX-049: 60d7c8817d8bd7aed07ded9a00d35b612bde32de. Merge и child имеют идентичное дерево e5d784a554dbc3d56c07795d875256375f3074f0, весь accepted manifest из 80 файлов подтверждён.
- Свежая сборка исходного родителя: TX049 3 группы PASS, CLI, 200-task scrolled drag и точные якоря PASS. Штатный normal TX044 scroll выдержал logged anchor checks, но завершился по существующему тайм-ауту 360 секунд. Подробно /private/tmp/tx049-parent-verification.md и исходный лог /private/tmp/tx049-parent-verification/scroll.log.

## Исправление интеграции, предложенное к приёмке

Три файла: docs/designs/ergasis-tx044.md (EGM интеграционный контракт), src/ergasis/Main.qml (detached taskRows привязка и замена десяти traversal текущего проекта), src/ergasis/workspace.hpp (read-only tasksForProject(path) по значению, несовпадающий путь пуст). Handler Workspace.changed использует отдельный свежий detached вызов, потому что порядок исполнения сигнала и переоценки reactive binding не гарантирован. Прежний публичный getter tasks остаётся. Состав строк, порядок, поля ревизий/счётчиков, правила якорей, поиск, выбор карточки и UX не меняются. Другие потребители (LinkMenu и т. п.) не затронуты. Принятые листовые ветки и их коммиты не изменены, новых коммитов пока нет.

- Goldfish независимого EGM-плана: LGTM.
- Goldfish фактического трёхфайлового diff: LGTM; последующая проверка логов подтвердила результаты. Обоснование: повторное вычисление Workspace.tasks при обходе QML reference sequence, а не изменение визуальной геометрии или тестов.

## Фактические проверки нового кандидата в TX-066

Изолированная свежая сборка Release из текущего parent worktree: /private/tmp/tx066-snapshot-verification/build. ERGASIS_BUILD_DESKTOP_TESTS=ON, ERGASIS_DEPLOY_QT=OFF, штатные Qt и yaml-cpp SDK. configure/build exit 0, app/CLI/smoke собраны.

Целевые проверки Qt QTest/CLI (изолированные временные проекты, offscreen, одинаковая fixture, исходные таймауты и критерии оставлены):

| Сценарий | До интеграционного исправления | После | Фактический результат |
|---|---:|---:|---|
| TX-044 штатная прокрутка 200 задач с граничными случаями | >360 с (timeout) | 17.36 с | PASS обе группы, измеренное ускорение >20.7× по нижней границе |
| TX-049 drag на прокрученной доске 200 задач | PASS, длительность не замерялась отдельным time | 2.68 с | PASS |
| TX-049 набор планирования + CLI | PASS | 20.10 с | PASS все три группы |

Во втором сценарии до и после отмены SC-007 −46 и SC-051 −88, после успешного drag следующий выживший SC-008 −46, цель SC-051 −88; значения совпали точно. В третьем сценарии проверены горизонтально скрытый/возвращённый Planned, 24 запрета и единственно допустимая пара, точные границы hotspot, атомарность истории/CLI/restart, ошибка блокировки, внешние обновления, минимальная 810 панель с пустым Planned, last Backlog и непросланным черновиком/focus. Исходные тесты не правились в этой интеграции.

Логи и прямые снимки: /private/tmp/tx066-snapshot-verification/{config.log,build.log,scroll.log,drag-anchors.log,planning.log,shots-scroll,shots-drag-anchors,shots-planning}.

Нативный GUI не занимался. Полный выпускной прогон на единственном окончательном интегрированном SHA TX063 остаётся отдельной обязательной проверкой, этим узким родительским тестом не подменяется.

## Точный состав приёмки

- Манифест: /private/tmp/tx066-snapshot-manifest.sha256; SHA-256 ef33c78508474cdfdc342a69100acd88472da5df7fea324316171b9a059ae8b8. Ровно три файла.
- Бинарно применимый diff: /private/tmp/tx066-snapshot-review.patch; SHA-256 4d6a241d05eb80ff137a5638c51f2ba6d0f7d427cf67a40c2be963bf8f3ef866. Reverse check против фактического рабочего дерева PASS. git diff --check PASS; индекс пуст.
- Для родительского коммита и слияния требуется собственная владельческая приёмка TX-066. Исполнитель не создавал коммит, не публиковал историю и не редактировал доску.

## Дополнительный точный полный offscreen desktop (завершён)

Пока готовилась передача на review, отдельный exact-candidate test_desktop.py с QT_QPA_PLATFORM=offscreen завершился exit 0, 20 групп PASS, без изменения кода или бинарника во время прогона. /private/tmp/tx066-snapshot-verification/full-offscreen.log и shots-full-offscreen. Проверены legacy/project isolation, Board/Table/Timeline/search, Board read и checkpoint, строгий links-preview, TX-044 scroll, 200-task drag anchors, все TX-049 сценарии, gallery 0/1/2/3/12 и TX-018 review/report. Это полный набор приложения на offscreen Qt, не нативная проверка системной оболочки macOS и не финальный интегрированный root release. Нативный GUI оставался в распоряжении TX047/050.
