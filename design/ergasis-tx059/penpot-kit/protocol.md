# TX-059 · Рабочая библиотека компонентов

18 декабря 2026 года. [Отдельная страница Penpot](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1) для поставки независимых от ширины вкладок деталей TX-059. Конкретная ширина верхнего переключателя Board и Table здесь не задаётся. На страницу перенесены компоненты из 17 SVG третьего раунда Astra, без целых экранов и финальных вариантов общей шапки. Статус рабочий, приёмка всей системы и проверка Qt проходят отдельно.

## Состав и проверка

Применён Design на этапе компонентов и состояний. Использованы точки входа design/ergasis-tx059/README.md и review.md, материалы geometry.py, detail.py и generate.py, элементы из screens/*.svg. Векторные значки и логотип извлечены из этих SVG. Экземпляры счётчика и меню проекта связаны с уже существующими мастерами TX-045 и TX-046 в том же файле. Код, Git и прежние страницы не менялись этим исполнителем.

- [Идентификаторы, контрольные суммы и ссылки](penpot.json). Все 38 компонентов и вариантов имеют хотя бы один экземпляр на демонстрационных бордах. Сверены размеры и свойства. Погрешность представления чисел учтена порогом 0,000001 px. Например, ширина одного мастера Due All в API равна 115,99999999999999 px, ширина его экземпляров — 116 px.
- [Повторное чтение Penpot](readback.json). В демонстрациях 87 связанных экземпляров, включая 18 из TX-045 и 4 из TX-046. Все связи разрешены. 299 нативных текстовых слоёв и ни одной растровой заливки. Идентификаторы вложенных мастеров, тексты и координаты находятся в данных проверки.
- Заголовки видов относятся к содержимому ниже верхней полосы. В них вложены настоящие экземпляры Open tasks, Mark all as read, Due и стрелка направления для узкой панели таблицы. Сохранены имена и параметры вариантов в Penpot.
- У Task drawer вложена редактируемая Task toolbar. Для закреплённой карточки показаны Hide и Close, для обычной — только закрытие. Версия 620 × 518 воспроизводит начало прокрутки компактного наложения и фокус Close.
- Состояния With due и No due для самого списка выбора выведены из той же геометрии, что и меню All. Меняется строка с галочкой и цвет текста по выбранному значению. Данные в демонстрациях иллюстративные.

## Компоненты

| Семейство | Варианты | Габариты |
| --- | --- | --- |
| [Phalanx home](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd430a0f29) | 1 | 150×50 |
| [Search project](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd4b4f3088) | 4 | 176×36, 220×36 |
| [Project row](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd4f2e2d96) | 8 | 204×43, 248×43 |
| [Due selector](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd525682fe) | 3 | 116×28 |
| [Due options](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd55027279) | 3 | 150×104 |
| [Open tasks](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd57649237) | 2 | 120×28 |
| [Mark all as read](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd5a4e58fc) | 2 | 116×28 |
| [Pinned task list](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd5e90fff8) | 1 | 242×88 |
| [Card actions](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd612552db) | 1 | 138×40 |
| [Due sort](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd66458e10) | 2 | 34×28 |
| [Task toolbar](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd6af9458e) | 4 | 700×57, 620×57, 592×57 |
| [View heading](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd6edaa497) | 4 | 228×130, 412×56, 228×182, 412×84 |
| [Task drawer](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd7bf50bfa) | 3 | 620×518, 592×818, 700×818 |

## Демонстрации

| Борд | Размер | Связанные экземпляры | Прямой экспорт |
| --- | --- | --- | --- |
| [Projects and search](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1ddd72265c12) | 1228×480 | 42 | [PNG](projects.png) |
| [View headings and Due](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1dddabd40a80) | 1404×508 | 27 | [PNG](headings.png) |
| [Task details and actions](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1dddafbbf722) | 1470×916 | 7 | [PNG](drawers.png) |
| [Compact drawer and variations](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=5aaf6a70-6328-807c-8009-1ddcd49004b1&selection=5aaf6a70-6328-807c-8009-1dddc2bc300e) | 916×916 | 11 | [PNG](compact.png) |

В Projects проверены положение логотипа 138×38 внутри области 150×50 со смещением (6, 6), центрирование над панелями 248 и 204 px, высота поля поиска, счётчики 6, 2, 0, 9999 и состояние фокуса. В Compact на ширине 592 видны заголовок, статус, действия, обсуждение и поле комментария. В Task details на 700 и 620 px читаются свойства. У компактного наложения сохранён индикатор прокрутки, у Close внутренняя рамка. Перекрытие командой Delete task нижней части панели действий предусмотрено исходным экраном.

## Отличия и ограничения

- В исходниках TX-059 у счётчика цифры 9 px и блок 9999 шириной 28 px. Применён принятый мастер TX-045 с JetBrains Mono 10 px и блоком 30×16, с тем же центром x=19. Смена затронула только новые производные строки. На обеих ширинах счётчики не касаются текста.
- В Penpot доступны статические начертания Golos Text и JetBrains Mono. Для промежуточных значений 450, 550 и 650 из SVG использованы 500, 600 и 700 соответственно. Для нативных границ кнопок применяется внутренняя обводка. Скругление и внешние размеры сохраняются.
- В сообщении TX-046 имя проекта экземпляра заменено на Oddssund по данным показа. Базовый мастер остался неизменным. Поиск, сортировка, раскрытие, сохранение и прокрутка в работающем приложении здесь не тестировались.
- Параллельный экспорт заголовков через /api/export вернул HTTP 500 с сообщением «page.evaluate: Target crashed». Повторный последовательный прямой экспорт того же борда прошёл успешно. Проверены все три выбора Due, перенос управляющих элементов на узкой панели, стрелки сортировки, отсутствие пересечений текста и видимость галочек.

## Сеанс

Проверены вкладки BrowserOS Neo перед началом. Общая служба Penpot до начала работы подтвердила отсутствие активных подключений. Через новую вкладку открыта установленная официальная связка Penpot MCP из общего runtime 2.18.6. Прочитан файл 6dcac7ed-b707-8045-8009-1833612d329c исходной ревизии 308. Изменения внесены только на страницу 5aaf6a70-6328-807c-8009-1ddcd49004b1. Повторное чтение относится к ревизии 314. Проверены четыре прямых PNG-экспорта [по размерам и контрольным суммам](exports.json). После работы в плагине выполнено отключение, подтверждён статус CONNECT MCP SERVER. Проверены вкладки до и после закрытия своей вкладки 891. Прежняя вкладка 889 оставлена без изменений.
