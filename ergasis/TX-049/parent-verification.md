# TX-049 — проверка принятого родительского дерева TX-066

- Ветка: codex/feature/TX-066.
- Фактический merge: c674897; родители c839ea663abcb28dda96dbaf6c66e9ef33e2a409 и 60d7c8817d8bd7aed07ded9a00d35b612bde32de.
- Git tree merge и принятого TX-049 совпадает побайтно: e5d784a554dbc3d56c07795d875256375f3074f0.
- Сравнены фактический набор файлов merge delta и принятый манифест: ровно 80 файлов, все SHA-256 совпадают. Индекс и worktree чистые. Принятые байты сохранены, включая известные исходные пробельные предупреждения 17 generated design lines; исходники production и EGM без предупреждений.
- Fresh Release build от actual TX-066 в /private/tmp/tx049-parent-verification/build: ergasis.app, ergasis-cli, ergasis-smoke. CMake configure-final.log и build-final.log завершились exit 0; включена штатная ERGASIS_BUILD_DESKTOP_TESTS=ON, ERGASIS_DEPLOY_QT=OFF, Qt/YAML SDK те же. Первая конфигурация без desktop-tests не имела smoke target, исправлено явной штатной опцией до сборки.
- Реальный targeted test_board_planning.py на фактическом родительском бинарнике Qt offscreen плюс CLI завершился exit 0. PASS horizontal clipped/revealed Planned; atomic planning (25 pairs, 8 bounds, stale/external/restart/CLI); 810 empty/last Backlog, draft retained, focus. /private/tmp/tx049-parent-verification/planning.log; /private/tmp/tx049-parent-verification/shots-planning.
- Нативное GUI-окно не использовалось; приоритет нативного окна у TX-047/050. Нативный полный mixed run предыдущего точного дерева TX049 завершился 19 PASS (отдельный отчёт TX049 с точным описанием пересборки). Полная выпускная регрессия на окончательном каскадном SHA остаётся частью TX063.

Дополнительная проверка этого же свежего родительского бинарника для 200-task drag и нормального TX044 scroll сейчас выполняется последовательно offscreen. Git/board/установленное приложение агент не менял.

- Свежий фактический родительский бинарник: test_board_scroll.py --board-planning-scroll на 200 задачах — PASS. Отмена: SC-007 −46 px и SC-051 −88 px, после успешного drop следующий выживший SC-008 −46 px, Planned SC-051 −88 px, точные совпадения. /private/tmp/tx049-parent-verification/drag-anchors.log, /private/tmp/tx049-parent-verification/shots-drag-anchors.
