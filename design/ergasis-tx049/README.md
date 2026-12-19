# TX-049 · Планирование перетаскиванием

18 декабря 2026. Владелец принял вид и механику единственной реальной цели Planned. **Переходные состояния сверены в Penpot и приняты владельцем 18 декабря 2026. Итоговая оболочка общей системы остаётся кандидатом для Penpot и приёмки владельцем.** Реализация Qt выполняется по переходной версии. [EGM-спецификация и проверки](../../docs/designs/ergasis-tx049.md).

## Переходная оболочка TX-049

[Отчёт Astra Max](review.md) · [Замеры и пробные жесты](verification.json) · [Живая страница Penpot](https://penpot.nykhord.tech/?screen=workspace&team-id=cfce75c2-8676-8005-8008-c92d325f39d2&project-id=cfce75c2-8676-8005-8008-c92d325fa785&file-id=6dcac7ed-b707-8045-8009-1833612d329c&page-id=d70e983d-3d82-803a-8009-1ddaab266f74) · [Протокол переноса](penpot-transition/protocol.md) · [ID и проверки](penpot-transition/penpot.json) · [Повторное чтение](penpot-transition/readback.json). На странице исследования 13 из 13 бордов, 798 нативных текстов, 28 связанных экземпляров, 100 из 100 проверок. PNG-экспорты — [запрет](penpot-transition/wide-invalid.png), [412 px](penpot-transition/split-412.png), [228 px](penpot-transition/narrow-228.png), [заполненная Planned](penpot-transition/narrow-occupied.png), [минимальное окно](penpot-transition/minimum-228.png).

- Полная доска — [контроль](wide-control.svg), [допустимая цель](wide-hover.svg), [отказ](wide-invalid.svg), [заполненная Planned](wide-occupied.svg).
- Панель 412 px — [контроль](split-control.svg), [цель появилась](split-eligible.svg), [наведение](split-412.svg).
- Панель 228 px — [контроль](narrow-control.svg), [цель появилась](narrow-eligible.svg), [наведение](narrow-228.svg), [заполненная Planned](narrow-occupied.svg).
- Окно 810 × 550 — [контроль](minimum-control.svg), [наведение](minimum-228.svg).

## Общая оболочка после TX-050

[Отчёт Astra Max](final-shell/review.md) · [Замеры и жесты](final-shell/verification.json) · [Геометрия](final-shell/bounds.json) · [Проверка компонентов 108 × 32](final-shell/tabs-integrity.json) · [Эталон до расширения вкладок](final-shell/before-tabs.json).

- Полная доска — [контроль](final-shell/wide-control.svg), [наведение](final-shell/wide-hover.svg), [отказ](final-shell/wide-invalid.svg), [заполненная Planned](final-shell/wide-occupied.svg).
- Панель 412 px — [контроль](final-shell/split-control.svg), [цель появилась](final-shell/split-eligible.svg), [наведение](final-shell/split-412.svg), [заполненная Planned](final-shell/split-occupied.svg).
- Панель 228 px — [контроль](final-shell/narrow-control.svg), [цель появилась](final-shell/narrow-eligible.svg), [наведение](final-shell/narrow-228.svg), [заполненная Planned](final-shell/narrow-occupied.svg).
- Окно 810 × 550 — [контроль](final-shell/minimum-control.svg), [наведение](final-shell/minimum-hover.svg), [отказ](final-shell/minimum-invalid.svg), [модально открытые подробности](final-shell/minimum-open.svg).

При TX-049 используются переходные кадры, при TX-050 проверяются обе версии и итоговая регрессия. В итоговом окне 810 × 550 открытая панель подробностей блокирует жест через подложку.

## Исходники и доказательства

Сохранены 13 + 16 редактируемых SVG, протоколы проверок BrowserOS Neo, генераторы, шаблоны и исходники использованного компонента TX-059. SVG идентичны исходным кадрам Astra Max. Файлы PNG-эталонов системных курсоров сохранены только как материалы визуального прототипа; Qt использует штатный курсор ОС. Остальные PNG и сгенерированный HTML с дублированными сценами не включены.

Исходники Astra Max сохранены с исходными настройками путей. Для повторной сборки в другом checkout уточнить переменную `ART` в `scenes.py` и `ASSETS` в `final-shell/tx059/geometry.py` (соответственно `design/assets/ergasis` и `design/assets`). Общие шрифты уже лежат в [assets/ergasis](../assets/ergasis/); перед генерацией копии HTML поместить их в локальный каталог `assets` данного набора (дубли не включать в Git). Затем `python3 scenes.py` или `python3 final-shell/generate.py`; итоговый генератор использует Pillow и исходники TX-059. Проверка `final-shell/check.py` сравнивала соответствующий снимок TX-059 из рабочей среды Astra Max. Её оригинальный результат и контрольные суммы сохранены отдельно. Исходные временные прототипы и 2× PNG находятся в `/private/tmp/tx049-astradesign`.

Пробные жесты в HTML не записывали карточки на диск. Приёмка визуального предложения ещё не доказывает обработку ввода, прокрутку, восстановление фокуса и сохранение статуса в Qt.
