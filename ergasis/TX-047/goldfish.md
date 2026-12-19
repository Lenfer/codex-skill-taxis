# TX-047 · независимый Goldfish — первичный обзор
База 7c588bd, worktree codex/feature/TX-047. Ознакомился с docs/designs/ergasis-tx047.md, Main.qml/Card.qml/ProjectRemovalDialog.qml, Workspace backend, tests/project_remove.cpp. Использовано только чтение. GUI и Git не менялись.

## Подтверждено в первичной реализации
- Точная цель локального canonical URL сверяется со списком; кандидаты fallback просматриваются ниже, затем выше через Project::preview, который отвергает lock и pending journal.
- На success настройки списка/имён/current и удаление checkpoint цели синхронизируются до публикации in-memory выбора. Fallback baseline сравнивается с preview; старые card waitingChanges/mark guards по пути.
- Второе подтверждение для активной папки использует snapshot ID/тип/текст черновика; Cancel не удаляет ввод; после успешного disconnect старые cards закрываются без повторного flush.
- Первый пункт Mark as read остаётся, Remove доступен текущей/фоновой папке; дефолт Cancel, Escape, Enter заданы явно.

## Findings, переданы исполнителю
1. IME direct commit + fail вместо scoped deferred continuation: EGM требует дождаться завершения композиции согласно target/current guard, не терять callback. Нужен cancellable token и реальная проверка.
2. previewRefresh остаётся true бессрочно; явное открытие уже выбранного пути блокируют ранние return в QML и C++. Следующий pending journal может стать permanent stuck, при нарушении требования, что независимое последующее событие и явное открытие сохраняют обычный контракт. Разграничить Remove-triggered refresh и subsequent ordinary recovery.
3. Existing failed-sync test перемещает QSettings path, E2 требует отказ того же backend, точные persisted keys (presence/values), active with/without fallback и restart. Нужна воспроизводимая проверка, особенно после восстановления доступа.
4. Старые CardView handlers pin/close/taskRequested/taskRemoved не guarded по projectPath. Guard all callbacks на границе synchronous changed / queued actions.
5. histories.remove(path) удаляет target undo stack, хотя это вне требований unread и прежний disconnect не очищал. Не расширять scope.
6. Один singleton UI removeErrorPath/Task/Text рискует затереть предыдущую ошибку другого проекта. Сделать scoped per-path, сохранить при успехе другой папки и refresh.
7. Dialog overall height unbounded при длинном дублированном имени/пути; draft list only bounded. Уместить обязательные действия на 810x550 даже для длинных путей.

Статус: исправления и повторная проверка ожидаются. LGTM пока не дан.

## Повторная проверка
- Все семь исходных замечаний закрыты: QML scoped pendingRemoveComposition с revalidation/current target/deadline; safe preview guard сбрасывается после устойчивой проверочной подписки, явное открытие выбранной папки корректно возобновляет recovery; старые callbacks scope по path, reveal захватывает path; undo histories больше не удаляется; per-path error map; path/main/draft identity прокручиваемы с фиксированными действиями.
- Native test /private/tmp/tx047-native-final.log: PASS project counts/Dock, Mark read, Remove fallback/rollback/restart, local merged writes. Test actual background removal failure with same physical INI backend via temporary owner directory read/execute-only permissions, exact settingsSnapshot before/after. Active UI second confirmation during same-backend failure leaves draft/card and error; after permissions restore UI retry succeeds (safe fallback skip valid pending journal; bytes journal and card unchanged; restart still doesn't recover unrelated journal; explicit open recovers). No fallback tested in separate fault/restart processes; exact keys and selected path, unread event persists after failure; successful retry after restart. Offscreen /private/tmp/tx047-remove-offscreen2.log also PASS with explicit isolated TaxisTest org (earlier test failing with Unknown Organization corrected without changing production persistence).
- Additional review found Show <task> after switching to project with same ID could focus cross-project card. Corrected final source: sidebar/split Show visible only for selected target and both call revealFailedRemoval(path, task), which verifies exact entry, selected status, card exists, and card.projectPath equals workspace.current. No concrete production issue remains.
- Native focused rerun required for final exact source after this small path guard. Initial full /private/tmp/tx047-full.log stops in pre-existing links-preview; target checks passed. The full suite is not declared PASS. Final integration root still needs full verification. No GUI run by reviewer and no code/Git writes.

**Static Goldfish LGTM** on revised actual production source; latest native exact targeted evidence to be provided by implementer. 

Final exact offscreen `/private/tmp/tx047-remove-final-offscreen.log` PASS including same-ID cross-project reveal guard. Final `LGTM` on production and targeted verification. Native first target PASS before path-only guard; exact last guard validated by offscreen. Full existing links-preview failure documented separately, does not establish a fully green release candidate. No unrelated production edits recommended.
