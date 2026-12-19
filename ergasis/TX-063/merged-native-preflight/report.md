# TX-063 · Предварительный полный native-прогон объединённого корня

## Проверенная версия

Ветка `codex/epic/TX-063`, HEAD `08a14c7287026e914f3d673d97b383f7ca3a442c` (Merge TX-065: Project badges, reading and safe removal), Git tree `89c585ce26e2efcabd358516349d059ef989ddbc`. В результате слияния объединены ранее принятые TX-044/049, TX-045/046/047, TX-048, TX-058. Исходники извлечены через `git archive` точного commit, без незакоммиченных карточек/памяти основного рабочего дерева.

## 1. Неизменённое дерево

- Исходники /private/tmp/tx063-merged-native-08a14c7/source, отдельная Release сборка Qt 6.8.3/CMake в build, config.log, build.log. Приложение, CLI и smoke собраны без ошибок.
- Полный тест `python3 -B source/src/ergasis/tests/test_desktop.py build/ergasis-smoke shots` запускался штатным нативным Cocoa renderer, без принудительного offscreen, масштабирования и basic render loop. Нативный Dock label проверялся в соответствующем scoped сценарии.
- `full.log`: PASS legacy, project isolation, Board/read/restart и все проверки TX-045/046/047 (с тем же backend, точным rollback, restart, черновиком и pending journal), local merged writes. Затем **exit 1** на существующей links-preview проверке `FAIL missing, clipped or incorrectly styled tag`. Этот класс временных ошибок геометрии Qt Quick уже воспроизводился на parent TX-065 до TX-047.

## 2. Один контролируемый повтор

- Отдельный свежий git archive того же HEAD: /private/tmp/tx063-merged-native-08a14c7-stabilized/source.
- Ранее независимо проверенный тестовый патч /private/tmp/tx046-parent-verification/timing-stabilized/timing-stabilized.patch применён чисто, без изменения production. Снимки двух деревьев различались только одним файлом `src/ergasis/tests/desktop_smoke.cpp` (прочие исходники те же). `adapted.patch` — фактический diff временных снимков. Патч ждёт ограниченную последовательность реально отрисованных стабильных кадров нужной плитки до действующих строгих проверок; допуски, перекрытия, типографика, доступность и навигация не ослаблены.
- Свежая Release сборка app/CLI/smoke: config.log, build.log. Нативный Cocoa полный повтор: **exit 0**, 26 строк PASS, `full.log`.
- Строгие links-preview обе группы прошли. TX-044 проверил независимые 200-task якоря, скрытые/пустые колонки, ширины и wheel. TX-049 проверил точные source/target offsets после drag/cancel, подложку, clipped target и восстановление hit test, матрицу 25 пар, реальный 810 пустой Planned/последний Backlog/черновик и focus heading. TX-045/046/047, gallery для 0/1/2/3/12, TX-018 read-only/report/Markdown/approval прошли. Независимые предупреждения `QUnifiedTimer::stopAnimationDriver: driver is not running` не повлияли на exit code.
- Прямые скриншоты в `/private/tmp/tx063-merged-native-08a14c7{,-stabilized}/shots`.

## Итог

Интеграционное поведение точного production tree 08a14c7 подтверждено полным native regression на изолированной сборке с проверенной стабилизацией timing-only test harness. Исходный **непатченный** native прогон не прошёл старую transient проверку; полный PASS относится к варианту, изменяющему только test. Коммиты, production, индекс и незакоммиченные карточки корневого дерева не менялись. Патч теста требует отдельного включения в согласованный итоговый scope. Полный релизный прогон будет необходим на окончательной версии после TX-064. GUI освобождён.
