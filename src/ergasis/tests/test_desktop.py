#!/usr/bin/env python3
"""Run the native Qt regression suite against disposable legacy project data."""
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(binary, sample, captures, startup=False):
    repository = Path(__file__).resolve().parents[3]
    attachments = sample / "ergasis" / "OS-005"
    attachments.mkdir(exist_ok=True, parents=True)
    shutil.copyfile(repository / "design/ergasis-0.4/ergazis-logo.png", attachments / "onboarding.png")
    result = attachments / "copy-notes.md"
    result.write_text("# Результат\n\nПроверить первый запуск и выбор папки проекта.\n")
    digest = sha256(result.read_bytes()).hexdigest()
    (sample / "ergasis.yaml").write_text("""schema_version: 1
project:
  name: Atsanda
  prefix: OS
next_number: 13
tasks:
  OS-001: ergasis/OS-001.yaml
  OS-005: ergasis/OS-005.yaml
  OS-012: ergasis/OS-012.yaml
""")
    (sample / "ergasis" / "OS-001.yaml").write_text("id: OS-001\ncaption: Подготовить первый релиз\nstatus: completed\n")
    (sample / "ergasis" / "OS-012.yaml").write_text("id: OS-012\ncaption: Проверить пустую папку\nstatus: completed\n")
    (sample / "ergasis" / "OS-005.yaml").write_text(f"""id: OS-005
caption: Собрать сценарий первого запуска
status: in_review
due_date: 2026-12-18
tags: [Интерфейс, Онбординг]
description: |
  Подготовить первый запуск и подсказки для пустой доски.
  Проверить выбор папки с `ergasis.yaml`.
  ![Старое вложение](ergasis/OS-005/onboarding.png)
attachments:
  - ergasis/OS-005/onboarding.png
  - ergasis/OS-005/copy-notes.md
comments:
  - actor: Владелец
    at: 2026-12-08T09:18:00Z
    body: Нужно объяснить, почему выбираем корень проекта.
  - actor: ИИ · ответ
    at: 2026-12-08T09:26:00Z
    body: Добавил подсказку и приложил вариант.
links:
  subtasks: [OS-012]
  depends_on: [OS-001]
meta:
  history:
    - actor: Владелец
      action: created
      at: 2026-12-07T08:18:00Z
    - actor: ИИ
      action: review_requested
      at: 2026-12-08T09:29:00Z
reviews:
  - round: 1
    state: changes_requested
    decision_at: 2026-12-07T09:18:00Z
    note: Уточнить подсказку о корне проекта.
  - round: 2
    state: pending
    summary: Сценарий первого запуска и подсказки для пустой доски
    files:
      ergasis/OS-005/copy-notes.md: {digest}
custom_legacy:
  keep: yes
""")

    (sample / "ergasis/TX-001.yaml").write_text("""id: TX-001
caption: Архивная карточка
status: in_review
description: Карточка старого формата.
reviews:
  - round: 1
    state: pending
    commit: aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
    summary: Проверены правки заголовка.
""", encoding="utf-8")
    with (sample / "ergasis.yaml").open("a", encoding="utf-8") as index:
        index.write("  TX-001: ergasis/TX-001.yaml\n")
    assets = sample / "design/assets"
    assets.mkdir(parents=True)
    shutil.copyfile(repository / "design/assets/taxis-symbol.svg", assets / "taxis-symbol.svg")
    env = dict(os.environ, QT_QUICK_BACKEND="software")
    if startup:
        other = sample.with_name("second project")
        shutil.copytree(sample, other)
        args = ["--smoke-startup", str(sample), str(other)]
    else:
        captures.mkdir(parents=True, exist_ok=True)
        args = [str(sample), str(captures)]
    subprocess.run([str(binary), *args], env=env, check=True, timeout=90)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="ergasis-desktop-test-") as directory:
        scratch = Path(directory).resolve()
        mode = sys.argv[2] if len(sys.argv) > 2 else None
        startup = mode == "--startup"
        captures = Path(mode).resolve() if mode and not startup else scratch / "captures"
        run(Path(sys.argv[1]).resolve(), scratch / "legacy", captures, startup)
