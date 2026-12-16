# Память проекта «Таксис»

16 декабря 2026 года подключён Memory Beacon. В начале чата прочитай SessionStart или выполни `./.bin/beacon start` из корня. [Сводка](projects/taxis/summary.md) и [реестр](projects/taxis/items.yaml) содержат текущий контекст. Входящие оригиналы хранятся в `eisodos/`, решения — в `memory/decisions/`.

После клонирования выполни `python3 .agents/skills/project-structure/scripts/setup_beacon.py taxis`. Если установщик находится вне общего каталога, добавь `--installer /путь/к/install.py`. Проверь доверие к SessionStart в Codex. Для первой проверки индекса в него должны входить все файлы установки, включая `.bin/beacon`, настройки, хуки и память.
