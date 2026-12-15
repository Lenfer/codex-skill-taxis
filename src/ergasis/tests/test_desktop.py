#!/usr/bin/env python3
"""Run the native Qt regression suite against disposable legacy project data."""
from hashlib import sha256
import json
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
type: feature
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


def diff_preview(binary, sample, captures):
    cards = sample / "ergasis"
    files = cards / "СВ-24"
    files.mkdir(parents=True)
    captures.mkdir(parents=True, exist_ok=True)
    q = lambda value: json.dumps(value, ensure_ascii=False)
    specs = [
        ("СВ-11", "Подготовить сводку", "backlog", "Финансы", 15),
        ("СВ-12", "Собрать заявки отдела", "backlog", "Отчёты", 15),
        ("СВ-13", "Сравнить тарифы", "backlog", "Цены", 18),
        ("СВ-14", "Обновить график", "backlog", "Отчёты", 19),
        ("СВ-18", "Проверить выгрузку", "planned", "Финансы", 17),
        ("СВ-19", "Запланировать сверку", "planned", "Склад", 18),
        ("СВ-32", "Проверить расчёт выручки", "in_progress", "Финансы", 16),
        ("СВ-35", "Сверить остатки на складе", "in_progress", "Склад", 17),
        ("СВ-24", "Отчёт по продажам за май", "in_review", "Отчёты", 14),
        ("СВ-37", "Обновить прайс-лист", "in_review", "Цены", 19),
    ]
    index = ["schema_version: 1", "project: {name: Север, prefix: СВ}", "next_number: 38", "tasks:"]
    for key, title, status, tag, due in specs:
        index.append(f"  {key}: ergasis/{key}.yaml")
        fields = [f"id: {key}", f"caption: {q(title)}", f"status: {status}",
                  f"tags: [{q(tag)}]", f"due_date: 2026-12-{due}"]
        if key == "СВ-24":
            header = fields[:4] + ["level: Высокий", "type: task"]
        else:
            (cards / f"{key}.yaml").write_text("\n".join(fields) + "\n", encoding="utf-8")
    (sample / "ergasis.yaml").write_text("\n".join(index) + "\n", encoding="utf-8")
    manifest = {}
    for name, size in [("Отчёт.pdf", 248 * 1024), ("Продажи.xlsx", 86 * 1024)]:
        data = (f"Ergasis visual fixture: {name}\n".encode() * size)[:size]
        (files / name).write_bytes(data)
        manifest[f"ergasis/СВ-24/{name}"] = sha256(data).hexdigest()

    header += ["#"] * (10006 - len(header))
    summary = "Добавил итог за май в отчёт и сверил сумму с продажами за четыре недели."
    reviews = [
        "reviews:",
        "  - round: 1",
        "    state: changes_requested",
        "    commit: 8f3c21a",
        "    decision_by: Владелец",
        "    decision_at: 2026-12-14T06:42:00Z",
        '    note: "Не хватает итогов за май."',
        "  - round: 2",
        "    state: pending",
        "    requested_by: ИИ",
        "    requested_at: 2026-12-14T08:14:00Z",
        f"    summary: {q(summary)}",
        "    files:",
        *(f"      {q(path)}: {digest}" for path, digest in manifest.items()),
    ]
    tail = ["attachments:", *(f"  - {q(path)}" for path in manifest), "links: {subtasks: [СВ-32]}"]
    normal = ["Сверить продажи за май.", "Добавил сводку по регионам.", "Суммы проверены."]

    def write_state(path, due, description, comments, extra_attachment=None):
        attachments = [*tail[:3], *([f"  - {q(extra_attachment)}"] if extra_attachment else []), tail[-1]]
        body = [*header, "description: |", *("  " + line for line in description),
                "  Сохранить таблицу с итогами.", "#", "#", "#", "#", "#",
                f"due_date: 2026-12-{due}", *attachments, *reviews, "comments:"]
        for number, comment in enumerate(comments, 1):
            body.extend([f"  - id: comment-{number}", "    actor: ИИ", "    at: 2026-12-14T08:14:00Z",
                         f"    body: {q(comment)}", "    #", "    #", "    #", "    #", "    #"])
        path.write_text("\n".join(body) + "\n", encoding="utf-8")

    old_description = ["Сверить продажи за май."]
    new_description = ["Сверить продажи по регионам с утверждённым отчётом за май.",
                       "Проверить итоги по кварталу."]
    write_state(cards / "СВ-24.yaml", 14, old_description, normal)
    write_state(sample / "example-after.yaml", 15, new_description, normal + ["Итоги по кварталу добавлены."])
    old_comments = [f"Черновик записи {i}." for i in range(1, 123)] + ["Проверю черновик таблицы. Напишу после сверки."]
    new_comments = [f"Уточнена запись {i}." for i in range(1, 123)]
    early_comments = new_comments[:61] + old_comments[61:]
    stress_description = ["Сверить продажи по всем регионам, проверить отмены и возвраты "
                          "и сопоставить цифры с утверждённым отчётом за май.", "Проверить итоги по кварталу."]
    old_attachment = "отчёты/сводка-за-май.xlsx"
    new_attachment = "отчёты/MaySales_Reconciliation_AllRegions_Approved_2026-12-15_final_20261215_112418.xlsx"
    write_state(sample / "stress-before.yaml", 15, old_description, old_comments, old_attachment)
    write_state(sample / "stress-first-block.yaml", 15, stress_description, old_comments, old_attachment)
    write_state(sample / "stress-early-comments.yaml", 15, stress_description, early_comments, old_attachment)
    write_state(sample / "stress-attachment.yaml", 15, stress_description, early_comments, new_attachment)
    write_state(sample / "stress-late-comments.yaml", 15, stress_description, new_comments + old_comments[-1:], new_attachment)
    write_state(sample / "stress-after.yaml", 15, stress_description, new_comments, new_attachment)
    write_state(sample / "stress-new.yaml", 15, stress_description, new_comments + ["Дополнить таблицу."], new_attachment)
    env = dict(os.environ, QT_QUICK_BACKEND="software")
    subprocess.run([str(binary), str(sample), str(captures), "--diff-preview"],
                   env=env, check=True, timeout=90)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="ergasis-desktop-test-") as directory:
        scratch = Path(directory).resolve()
        mode = sys.argv[2] if len(sys.argv) > 2 else None
        startup = mode == "--startup"
        captures = Path(mode).resolve() if mode and not startup else scratch / "captures"
        binary = Path(sys.argv[1]).resolve()
        if mode == "--diff-preview":
            diff_preview(binary, scratch / "review", Path(sys.argv[3]).resolve())
        else:
            run(binary, scratch / "legacy", captures, startup)
