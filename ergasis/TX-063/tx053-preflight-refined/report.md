# TX-063 / TX-053 · уточнение интеграционного тестового кандидата

В независимом Goldfish-ревью выявлено превышение директивы репозитория в 200 строк в расширенном тестовом `workspace_table_read.hpp` (231 строка). Скопирован весь предыдущий предпросмотр с полным native PASS в отдельную исходную папку `source/`. Только новая агрегирующая проверка вынесена в `workspace_table_read_aggregate.hpp`. Теперь основной тест 198 строк, новый заголовок 38 строк. Все шесть вызовов с теми же входными числами, те же проверяемые Workspace aggregate / sidebar badges / native Cocoa Dock label, та же production-привязка bindDockBadge.

SHA:
- `src/ergasis/tests/workspace_table_read.hpp` 577daf7934ce1e8c7999ff5cda7bed274a01eda64275d0b4e66d1aaa0e62e802
- `src/ergasis/tests/workspace_table_read_aggregate.hpp` ba23d099bd61b4961faa175fe501f255c5115b65fdf60455b3008fcdc7e52f17

`aggregate-refactor.patch` — два файла относительно предшествующего точного native PASS. `preview-053-final.patch`/ `preview-053-final.sha256` — итоговая комбинация десяти файлов относительно интегрированного TX052. Восемь остальных исходных SHA совпадают с предыдущей девятифайловой картой, проверено 10/10. Ни один production файл не изменился. Предыдущий точный кандидат и его доказательства сохранены в `/private/tmp/tx063-053-preflight` без перезаписи. В нём один полный native regression с 37 PASS строками, exit 0.

Свежая Release smoke сборка (`config.log`, `build.log`) успешна. Точный вынесенный fixture offscreen (`cross-offscreen.log`) PASS exit 0: все шесть aggregate/sidebar проверок и исходный TX053, checkpoint restart. Нативное чтение Dock в offscreen не выполнялось. Новое isolated native испытание ожидает выделенного GUI slot корневого оркестратора либо выполняется на финальном реальном кандидате в рамках обязательного общего полного прогона. Историческое доказательство actual Cocoa Dock для прежнего identically-behaving fixture сохранено в предыдущем native log. Git, индекс, рабочие ветки, проект, карточки, память, установленное приложение не изменялись.

## Заключительная native-проверка уточнённого кандидата

Отдельный разрешённый слот GUI, точный новый Release smoke: `python3 -B source/src/ergasis/tests/test_workspace_table_read.py build/ergasis-smoke shots/native` — exit 0 (`cross-native.log`). Все шесть проверок project sidebar / actual native Cocoa Dock label PASS с прежней последовательностью 1→0→3→1→4→1; исходный Table/Board scope, hidden Due, rollback/retry, viewport, новый event и checkpoint restart PASS. Native GUI освобождён. После прогона 10/10 SHA нового кандидата и 9/9 SHA предыдущего кандидата подтверждены. Полный native suite уточнённого source не дублировался по решению оркестратора, он будет запущен на реальном окончательном merge; предыдущий полный PASS относится к предыдущей точной девятифайловой карте. Независимый Goldfish подтвердил точную неизменность assertions, все шесть вызовов и лимит строк, LGTM.
