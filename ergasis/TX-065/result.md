# TX-065 · Интеграция функций проектов

## Точный результат

Ветка `codex/feature/TX-065`, HEAD `602ca0e8436e1cd784b990bcc2a73cacee495667`, tree `c29c402eb59239bd8537656634bc1d43f08571a6`. База TX-063 `7bb75b7`. Рабочее дерево чистое. Последний merge TX-047 и принятый дочерний commit `99f4445` имеют идентичные деревья Git. Все 65 изменённых или добавленных файлов из принятого манифеста TX-047 совпали SHA-256.

История в пределах `7bb75b7..602ca0e`:

- 97a0dc5 TX-045: показывать непрочитанные события проектов и Dock.
- 69166b3 Merge TX-045 into TX-065.
- a2a9a07 TX-046: Mark project changes as read.
- 7c588bd Merge TX-046: Mark project changes as read.
- 99f4445 TX-047: Safely remove projects from list.
- 602ca0e Merge TX-047: Safe project removal.

В точном групповом наборе 89 путей, манифест `/private/tmp/tx065-final-manifest.sha256`, патч `/private/tmp/tx065-final-review.patch` (2 982 817 байт, SHA-256 b9d27d35096953b79c279de3199812831dc5671890bda21b46c8529ecbfa22e0). В полном диапазоне `git diff --check` обнаружены четыре конечные пустые строки в ранее принятых дизайн-артефактах TX-047 (`generate.py`, `review.md`, `shapes.py`, `shell.py`). Производственные файлы без whitespace-замечаний; согласованные хеши сохранены, изменений не сделано.

## Совместная проверка

- Свежая конфигурация Qt 6.8, Release, основное приложение, CLI и smoke собраны из фактического родительского дерева в изолированном каталоге `/private/tmp/tx065-final-build`. Логи `tx065-final-config.log`, `tx065-final-build.log`.
- `QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software ergasis-smoke --project-unread` на новом бинарнике точного родителя: **exit 0**, четыре группы PASS, `/private/tmp/tx065-final-target.log`.
  - TX-045: счётчики проектов, чекпойнты, completion, ошибки фонового проекта и повтор; реальный Cocoa Dock label в offscreen не проверяется (Cocoa-ветка проверки пропущена платформенным условием).
  - TX-046: дубли имён/ID, идентичность, отказ/cutoff, завершённые, restart, pinned context menu и черновик.
  - TX-047: подтверждения удаления, отказ на том же backend после согласия, сохранённый черновик, exact prior keys, успешный повтор, skip pending journal, явное восстановление, предыдущая папка, последняя папка, отказ без fallback и повтор после restart.
  - Локальные изменения, зеркальные связи, undo/redo и immediate deletion counts.
- Прямые offscreen PNG в `/private/tmp/tx065-final-shots`.
- Нативный Cocoa целевой тест на идентичном дочернем tree `99f4445` до слияния: `/private/tmp/tx047-native-final-exact.log`, exit 0, все четыре группы, включая актуальный Dock label. Native proof подтверждён идентичностью дерева; новый parent regression повторён offscreen, так как GUI используется параллельной TX-050.
- Полный нативный smoke TX-047 до последнего path-only guard завершился на ранее воспроизведённом transient `counter overlap or clipping` в links-preview; строгий отдельный links-preview на точной финальной версии offscreen PASS обе группы. Разрешение проблемы harness и полный актуальный release smoke на объединённом корне остаются условиями приёмки релизного кандидата. Историю, файлы и установленное приложение не изменял.

## Итог

Совместимость принятых TX-045, TX-046 и TX-047 подтверждена свежей целевой сборкой фактической родительской ветки и её целевыми тестами. Группа готова к отдельной приёмке владельцем и, после разрешения, слиянию в непосредственную TX-063. Полный интеграционный release smoke ещё не выполнен.
