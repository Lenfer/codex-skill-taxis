# TX-048 · Техническая приёмка

Рабочее дерево: /Users/lenfer/.codex/worktrees/tx048/codex-skill-taxis; ветка codex/task/TX-048, родитель codex/epic/TX-063. Изменения локальные, коммитов нет.

Результат: штатная поставка macOS теперь публикует Ergazis.app, сохраняет Contents/MacOS/ergasis, bin/ergasis-cli, CFBundleName=Ergasis, CFBundleIdentifier=local.taxis.ergasis, настройки и CLI. Перенос наружного имени необходим, поскольку при исходном имени каталога ergasis.app обе правки ключей имён не меняли подпись Dock.

Проверки 18.12.2026:
- CMake / Qt локальный SDK, Release, ERGASIS_DEPLOY_QT=OFF: сборка, первая и повторная установка в префикс с существующим старым каталогом, старый маркер сохранён, install manifest новых путей, otool RPATH новый путь, CLI --help, desktop startup PASS.
- ERGASIS_DEPLOY_QT=ON: сборка и macdeployqt в изолированном временном каталоге, codesign --verify --deep --strict (bundle), CLI signature PASS. CLI --help и test_desktop.py --startup прошли без унаследованных путей DYLD/QML.
- test_cli.py с установленным bin/ergasis-cli PASS.
- test_macos_install.py: 2 regression tests PASS.
- Реальная проверка rollback: копия старого runnable комплекта; CMake publish с каталогом bin без права записи. После искусственного отказа первой миграции и повторной установки прежние GUI/CLI совпали по SHA-256, CLI --help и desktop startup PASS для обеих проверок. Новая неполная пара не опубликована.
- Реальный native Dock hover на /private/tmp/tx048-candidate/deployed/Ergazis.app/Contents/MacOS/ergasis: PID 77353, завершён; новый PID 77730, завершён. Снимки /private/tmp/tx048-candidate/deployed-hover-1.png и /private/tmp/tx048-candidate/deployed-hover-2.png визуально показывают «Ergazis». AX имена сохранены в deployed-dock-{1,2}.txt в том же каталоге.
- Нативное меню через System Events: существующий PID 29643 — Apple, Ergasis; кандидат PID 80722 — Apple, Ergasis. Кандидат завершён. Глобальное приложение не изменялось; его процесс оставлен работающим.
- git diff --check без ошибок.

Проверки вне sandbox потребовались вследствие сбоя Qt CPU detection (NEON) при запуске под sandbox. Локальные проверки собранного пакета успешны. Windows/Linux и release CI целиком не запускались; изменения пути и выкладки ограждены APPLE, тест публикации в macOS CI.

Изменённые файлы: docs/designs/ergasis.md, README.md, .github/workflows/check.yml, src/ergasis/CMakeLists.txt, src/ergasis/publish-macos-bundle.cmake (новый), src/ergasis/tests/test_macos_install.py (новый), src/project-structure/scripts/open-ergasis.sh. Документация проверена Goldfish перед реализацией. Требуется независимая приёмка diff согласно EGM.

Независимая проверка diff обнаружила возможность перемешивания GUI и CLI при одновременной выкладке. Исправлено устойчивой блокировкой префикса `.ergasis-install.lock`, удерживаемой до окончания процесса CMake (включая откат). Третий regression-test держит блокировку, запускает двух издателей, подтверждает ожидание обоих, затем согласованную итоговую пару и сохранённый inode lock-файла. Все 3 теста PASS. Контрольный тест на копии без блокировки закономерно FAIL на проверке ожидания двух издателей. Повторная реальная установка подписанного QT-деплоя с блокировкой, обе проверки подписи, CLI --help и desktop startup PASS. Журнал: /private/tmp/tx048-candidate/reinstall-with-lock.log.
