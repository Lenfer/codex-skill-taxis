# TX-063 ← TX-065. Проверка разрешения конфликтов

Исходная объединяемая история: TX-063 HEAD 368efd9 (принятая TX-066, включая detached snapshot), MERGE_HEAD 602ca0e (принятая TX-065). Сохранены оба набора изменений. Разрешены ровно шесть конфликтных файлов; исполнитель не создавал коммиты, не добавлял файлы в индекс и не менял карточки/память.

- design/README.md: сохранены все разделы TX-045/046/047 и TX-049; старые исходные макеты/ссылки не переписаны.
- src/ergasis/CMakeLists.txt: объединён перечень QML в приложении и smoke resource (BoardPlanningDrag, BoardDraggingPreview, BoardLaneList, ProjectRemovalDialog); тесты проектов/WorkspaceRemoval сохранены штатным auto-merge.
- src/ergasis/Main.qml: сохранены detached taskRows, якоря и planned drag; при сообщении в видимой sidebar источники ошибок проекта отображаются на самой панели, при скрытой — общий workspace.message, в обеих конфигурациях добавляется отдельное planningMessage. При Workspace.changed перенос отменяется на сменившийся путь даже если следующая задача имеет тот же ID; успешное отключение текущего проекта очищает старое planningMessage.
- src/ergasis/workspace.cpp: сохранены новый openProject с безопасным preview refresh, clearPlanningMessage при открытии другого проекта и транзакционное planBacklog. Устаревший дублирующий disconnectProject исключён: принятая TX-047 Workspace::disconnectProject реализована в workspace_remove.cpp.
- src/ergasis/workspace.hpp: объединены свойства planningMessage, sourceMessage, методы и состояния удаления/read failures, планирования и snapshot.
- src/ergasis/tests/desktop_smoke.cpp: объединены подключения 044/049 и декларации 045/046/047/локальных unread; оба набора режимов тестов сохранены.

Проверены отсутствие конфликтных маркеров и whitespace в шести файлах. Производственные исходники и документация конфликтного разрешения чистые по git diff --check; принятые ранее generated design bytes сохранились. Не применял тестовую стабилизацию links-preview и не менял отдельные родительские ветки.

Свежая Release сборка Qt 6.8 app/CLI/smoke из фактического объединённого дерева:
- /private/tmp/tx063-merge065-build ; конфигурация /private/tmp/tx063-merge065-config.log, сборка /private/tmp/tx063-merge065-build.log: exit 0.
- /private/tmp/tx063-merge065-project.log: exit 0, все четыре штатные группы project-unread / mark / remove / local writes; проверены pending journal, rollback, restart и scope. В offscreen не утверждается фактическая системная метка Cocoa Dock; нативная релизная проверка остаётся позже.
- /private/tmp/tx063-merge065-scroll.log: exit 0, 200-task независимые якоря, wheel/search/drawer, устойчивость при восстановлении пустых/скрытых колонок.
- /private/tmp/tx063-merge065-planning.log: exit 0, запрещённые 24 пары, разрешённый перенос, clipping/restoration, атомарный backend, минимум 810 и сохранённый черновик/фокус.
- /private/tmp/tx063-merge065-drag-anchors.log: exit 0, SC-007 −46 → SC-008 −46, SC-051 −88 точно сохранён.
- /private/tmp/tx063-merge065-cross.cpp, /private/tmp/tx063-merge065-cross.log: дополнительный временный тестовый executable, скомпонованный из точно тех же production objects и QML resources фактической объединённой сборки. Создал два проекта с одинаковыми именами/ID, начал мышью реальный перенос, сменил проект во время удержания, проверил отсутствие ghost drag и неизменность обеих YAML; проверил сохранение существующих unread после планирования и mark фонового проекта, затем вызвал production QML подтверждение активного удаления и проверил переход на безопасный fallback, очистку старого planningMessage и сохранность обеих YAML. Exit 0. Тест временный, не меняет production или штатные тесты.

Все проверки offscreen, QT_QUICK_BACKEND=software. Нативный итоговый release smoke точной интеграции с TX-064 предстоит по плану TX-063. Отдельно ранее известный неточный указатель Penpot TX-045 и устаревший статус итоговой шапки TX-049 в design/README.md в этом конфликтном разрешении не менялись, так как не относятся к необходимой merge-логике.
