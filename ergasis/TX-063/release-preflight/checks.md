# Предварительные проверки CI

Проверено на текущем принятом корне 08a14c7 и изолированном полном интеграционном кандидате TX-053, источники которого в /private/tmp/tx063-053-preflight-refined/source. Исходный CLI из предыдущей сборки /private/tmp/tx063-053-preflight/build/ergasis-cli; последующая коррекция меняет только тестовый заголовок, не код CLI.

| Проверка | Источник | Результат |
| --- | --- | --- |
| `python3 src/deploy/check.py` | Фактический корень 08a14c7 | PASS, skill entry point и Git ignore |
| `python3 src/tests/test_release.py` | Фактический корень 08a14c7 (нужна история Git) | 4/4 PASS |
| `python3 src/tests/test_cleanup.py` | Временный интеграционный исходник | 1/1 PASS |
| `python3 -m unittest discover -s src/ergasis/tests -p 'test_compare*.py'` | Временный интеграционный исходник | 13/13 PASS |
| `python3 src/ergasis/tests/test_macos_install.py` | Временный интеграционный исходник, CMake из проверенного SDK добавлен в PATH | 3/3 PASS |
| `python3 src/ergasis/test_cli.py /private/tmp/tx063-053-preflight/build/ergasis-cli` | Временный интеграционный исходник, нативный Qt CLI вне sandbox | PASS: семь проектов с совпадающими ID, чтение, ревизии, комментарии, переходы, ревью, sync и staged snapshot |

Первый запуск release tests в архивном исходнике без .git не прошёл из-за отсутствия источника для локального git fetch; повтор на фактическом репозитории прошёл. Первый запуск теста установки не нашёл cmake в PATH, повтор с уже имеющимся SDK прошёл. Тестовые данные и Git-репозитории создавались только во временных каталогах. Установленное приложение не изменялось.

Это предварительное доказательство. После фактического слияния TX-064 и согласованного интеграционного изменения повторить проверки на окончательном кандидате, включая нативный desktop smoke и проверку собранного пакета. Удалённые Windows/Linux CI здесь не запускались.

## Предварительный macOS-пакет

Первый временный installation из уже собранного SDK-кандидата создал пакет, но запуск app и CLI упал с Library not loaded: @rpath/libyaml-cpp.0.8.dylib. Причина: локальный CMake конфиг использовал динамический yaml-cpp SDK, в отличие от путей CI. В новой изолированной сборке применена конфигурация CI: ERGASIS_FETCH_YAML_CPP=ON, FETCHCONTENT_SOURCE_DIR_YAML_CPP на проверенный локальный checkout точного тега 0.8.0 (f7320141120f720aecc4c32be25586e7da9eb978), ERGASIS_DEPLOY_QT=ON. Сеть не требовалась.

- Configure, build, install: exit 0. [Конфигурация](tx063-package-static-config.log), [сборка](tx063-package-static-build.log), [пакет](tx063-package-static-install.log).
- Подписи app и CLI: codesign --verify PASS.
- Нативный запуск packaged Ergazis с очищенными QT_PLUGIN_PATH/QML путями: PASS, открылась legacy board.
- Packaged CLI --help и check фактической доски: PASS, ошибки/repairs пусты.
- Пакет находится только в /private/tmp/tx063-package-static-preflight, установленного приложения не касался. Сборка не является окончательным merge SHA.
