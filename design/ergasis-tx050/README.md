# Эргазис · TX-050 · Полноразмерная карточка

Владелец принял дополнительный макет D050 для реализации TX-050. Открытая карточка при любом размере окна начинается от верхней кромки и закрывает правую часть рабочей области. Нажатие на полупрозрачный серый фон закрывает обычную карточку или скрывает закреплённую. До закрытия применяются действующие проверки сохранения и подтверждение удаления черновика.

[24 редактируемых экрана в Penpot](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=aa4089db-8bf9-803a-8009-1e08c9d68f36) · [Протокол, геометрия и карта замен TX-059](penpot-final/protocol.md) · [Идентификаторы и контрольные суммы](penpot-final/penpot.json) · [Прежние закрытые состояния TX-059](../ergasis-tx059/README.md)

К системе TX-059 добавлены 13 мастеров, включая варианты ширины карточки. Сохранены связи с вкладками, логотипом, поиском, проектами и панелями инструментов. Использованы Golos Text и JetBrains Mono. Для визуальной проверки применён Design с Impeccable 4.13.16 на версии e27f603ee6259fd7a7bc1429b9006a1bb3f16bca.

В 21 исходнике сохранена принятая векторная композиция. У трёх состояний с суффиксами guard, return и menu в отдельный SVG включены также слои диалога, фокуса или меню по координатам их нативных экземпляров Penpot. Обобщённые данные задач служат для проверки интерфейса.

В корне репозитория выполнить `python3 -B design/ergasis-tx050/penpot-final/verify.py`. Скрипт использует стандартную библиотеку Python. Он проверяет сохранённые данные чтения Penpot, подписи каждого SVG, связи, геометрию и прямые PNG. Проверку приложения следует проводить отдельно.

| № | Векторное состояние | Размер | Прямой экспорт Penpot |
| --- | --- | --- | --- |
| 01 | [board-1360-ordinary](screens/board-1360-ordinary.svg) | 1360 × 850 | [PNG](penpot-final/board-1360-ordinary.png) |
| 02 | [board-1360-pinned](screens/board-1360-pinned.svg) | 1360 × 850 | — |
| 03 | [table-1360-ordinary](screens/table-1360-ordinary.svg) | 1360 × 850 | — |
| 04 | [table-1360-pinned](screens/table-1360-pinned.svg) | 1360 × 850 | — |
| 05 | [board-1024-ordinary](screens/board-1024-ordinary.svg) | 1024 × 850 | — |
| 06 | [board-1024-pinned](screens/board-1024-pinned.svg) | 1024 × 850 | — |
| 07 | [table-1024-ordinary](screens/table-1024-ordinary.svg) | 1024 × 850 | — |
| 08 | [table-1024-pinned](screens/table-1024-pinned.svg) | 1024 × 850 | [PNG](penpot-final/table-1024-pinned.png) |
| 09 | [board-810-ordinary](screens/board-810-ordinary.svg) | 810 × 550 | — |
| 10 | [board-810-pinned](screens/board-810-pinned.svg) | 810 × 550 | — |
| 11 | [table-810-ordinary](screens/table-810-ordinary.svg) | 810 × 550 | — |
| 12 | [table-810-pinned](screens/table-810-pinned.svg) | 810 × 550 | [PNG](penpot-final/table-810-pinned.png) |
| 13 | [board-1360-pinned-stress](screens/board-1360-pinned-stress.svg) | 1360 × 850 | — |
| 14 | [board-1024-pinned-stress](screens/board-1024-pinned-stress.svg) | 1024 × 850 | — |
| 15 | [board-810-pinned-stress](screens/board-810-pinned-stress.svg) | 810 × 550 | — |
| 16 | [table-810-pinned-scroll](screens/table-810-pinned-scroll.svg) | 810 × 550 | — |
| 17 | [table-1360-pinned-expand](screens/table-1360-pinned-expand.svg) | 1360 × 850 | — |
| 18 | [table-1024-pinned-expand](screens/table-1024-pinned-expand.svg) | 1024 × 850 | — |
| 19 | [table-810-pinned-expand](screens/table-810-pinned-expand.svg) | 810 × 550 | [PNG](penpot-final/table-810-pinned-expand.png) |
| 20 | [board-810-pinned-focus](screens/board-810-pinned-focus.svg) | 810 × 550 | — |
| 21 | [table-1024-ordinary__guard](screens/table-1024-ordinary__guard.svg) | 1024 × 850 | — |
| 22 | [table-1024-ordinary__return](screens/table-1024-ordinary__return.svg) | 1024 × 850 | — |
| 23 | [board-1360-pinned__menu](screens/board-1360-pinned__menu.svg) | 1360 × 850 | — |
| 24 | [board-1360-other](screens/board-1360-other.svg) | 1360 × 850 | — |
