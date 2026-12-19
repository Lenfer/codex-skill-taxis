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


def run(binary, sample, captures, startup=False, model=False):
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
    if not startup:
        cli = binary.with_name("ergasis-cli" + binary.suffix)
        if not cli.is_file():
            raise FileNotFoundError(cli)
        env["ERGASIS_TEST_CLI"] = str(cli)
    if model:
        target = sample / "ergasis/OS-012.yaml"
        target.write_text(target.read_text().replace("completed", "backlog"))
        for flag in ("--model-only", "--model-restart"):
            subprocess.run([str(binary), *args, flag], env=env, check=True, timeout=60)
        return
    subprocess.run([str(binary), *args], env=env, check=True, timeout=90)


def board_read(binary, scratch, captures):
    sample = scratch / "board"
    cards = sample / "ergasis"
    cards.mkdir(parents=True)
    index = "schema_version: 1\nproject: {name: Board, prefix: QA}\nnext_number: 7\ntasks:\n"
    for number, status in enumerate(("backlog", "planned", "in_progress", "blocked", "in_review", "completed"), 1):
        key = f"QA-{number:03}"
        index += f"  {key}: ergasis/{key}.yaml\n"
        (cards / f"{key}.yaml").write_text(
            f"id: {key}\ncaption: Initial {number}\nstatus: {status}\n"
            "meta: {history: [{action: created, actor: Test}]}\n", encoding="utf-8")
    (sample / "ergasis.yaml").write_text(index, encoding="utf-8")
    shutil.copytree(sample, scratch / "other")
    (scratch / "other" / "ergasis.yaml").write_text(index.replace("name: Board", "name: Oddsund"))
    shutil.copyfile(Path(__file__).resolve().parents[3] / "design/assets/taxis-phalanx-mark.svg", sample / "logo.svg")
    (sample / "ergasis.yaml").write_text(index.replace("name: Board", "name: Taxis, logo: logo.svg"))
    env = dict(os.environ, QT_QUICK_BACKEND="software")
    for mode in ("--board-read", "--board-restart"):
        subprocess.run([str(binary), str(sample), str(captures), mode], env=env, check=True, timeout=60)


def diff_preview(binary, sample, captures, review=False, export_project=False):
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
            if review and key == "СВ-37":
                attachment = cards / key / "Прайс.csv"
                attachment.parent.mkdir()
                attachment.write_text("Товар,Цена\nА,150\n", encoding="utf-8")
                fields.extend(["level: Обычный", f"attachments: [{q('ergasis/' + key + '/Прайс.csv')}]"])
            (cards / f"{key}.yaml").write_text("\n".join(fields) + "\n", encoding="utf-8")
    (sample / "ergasis.yaml").write_text("\n".join(index) + "\n", encoding="utf-8")
    manifest = {}
    for name, size in [("Отчёт.pdf", 248 * 1024), ("Продажи.xlsx", 86 * 1024)]:
        data = (f"Ergasis visual fixture: {name}\n".encode() * size)[:size]
        (files / name).write_bytes(data)
        manifest[f"ergasis/СВ-24/{name}"] = sha256(data).hexdigest()

    if not review:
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

    if review:
        # 31 revisions of the description and three comments produce 124 real
        # changes without inflating the number of comments in the final card.
        def write_revision(path, revision, last=()):
            body = [*header, "due_date: 2026-12-14", *tail, *reviews,
                    f"description: Сверить продажи за май. Версия {revision}.", "comments:"]
            for number, comment in enumerate(normal, 1):
                body.extend(["    #"] * 5)
                body.extend([f"  - id: comment-{number}", "    actor: ИИ",
                             "    at: 2026-12-14T08:14:00Z", f"    body: {q(comment + ' ' + str(revision))}"])
            body.extend(["    #"] * (10308 - len(body)))
            body.extend([*last, "meta:", "  history: []"])
            path.write_text("\n".join(body) + "\n", encoding="utf-8")

        draft = ["  - body: |", "      Проверю черновик таблицы.", "      Напишу после сверки."]
        write_revision(cards / "СВ-24.yaml", 0, draft)
        for revision in range(1, 32):
            write_revision(sample / f"revision-{revision}.yaml", revision, draft)
        write_revision(sample / "removed.yaml", 31)
        write_revision(sample / "incoming.yaml", 31, ["  - body: Дополнить таблицу."])
        env = dict(os.environ, QT_QUICK_BACKEND="software", QT_QPA_PLATFORM="offscreen",
                   TZ="Europe/Moscow", ERGASIS_REDUCED_MOTION="1")
        subprocess.run([str(binary), str(sample), str(captures), "--review-preview"],
                       env=env, check=True, timeout=90)
        if export_project:
            # Preserve the final board separately from the replay history.
            # A fresh project load alone cannot reconstruct unread events.
            project = captures / "north"
            project.mkdir()
            shutil.copyfile(sample / "ergasis.yaml", project / "ergasis.yaml")
            shutil.copytree(cards, project / "ergasis")
        return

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


def links_preview(binary, sample, captures):
    cards = sample / "ergasis"
    cards.mkdir(parents=True)
    captures.mkdir(parents=True, exist_ok=True)
    tasks = [
        ("СВ-32", "Проверить расчёт выручки", "in_progress", "parent: СВ-12"),
        ("СВ-35", "Сверить остатки на складе", "in_progress", ""),
        ("СВ-24", "Отчёт по продажам за май", "in_review",
         "parent: СВ-12, children: [СВ-25], subtasks: [СВ-25, СВ-26], depends_on: [СВ-18]"),
        ("СВ-2026-00000037", "Обновить прайс-лист", "in_review", "children: [СВ-38]"),
        ("СВ-12", "Подготовить отчётность за май", "completed", "children: [СВ-24]"),
        ("СВ-31", "Разослать отчёт по филиалам", "completed", "depends_on: [СВ-24]"),
        ("СВ-33", "Передать сводку в бухгалтерию", "completed", "depends_on: [СВ-24]"),
        ("СВ-18", "Получить итоговые данные за май", "completed", "blocks: [СВ-24]"),
    ]
    tasks.extend((f"СВ-{i}", f"Сверить суммы по филиалам {i}", "completed", "")
                 for i in (25, 26, 27, 28, 29, 30, 38))
    index = ["schema_version: 1", "project: {name: Север, prefix: СВ}", "next_number: 39", "tasks:"]
    for key, title, status, links in tasks:
        index.append(f"  {key}: ergasis/{key}.yaml")
        tag = "ОченьДлинноеНазваниеТегаБезПробелов" if key.endswith("37") else "Отчёты"
        extra = ""
        if key == "СВ-32":
            tag = "Финансы, Отчёты, Май"
            extra = "due_date: 2026-12-16\nlevel: normal\nattachments:\n"
            (cards / key).mkdir()
            for i in range(12):
                attachment = cards / key / f"file-{i}.txt"
                attachment.write_text(str(i), encoding="utf-8")
                extra += f"  - ergasis/{key}/{attachment.name}\n"
            extra += "comments:\n" + "".join(f"  - body: Комментарий {i}\n" for i in range(4))
        elif key == "СВ-35":
            tag = ""
        (cards / f"{key}.yaml").write_text(
            f"id: {key}\ncaption: {title}\nstatus: {status}\ntags: [{tag}]\nlinks: {{{links}}}\n{extra}",
            encoding="utf-8")
    (sample / "ergasis.yaml").write_text("\n".join(index) + "\n", encoding="utf-8")
    env = dict(os.environ, QT_QUICK_BACKEND="software")
    subprocess.run([str(binary), str(sample), str(captures), "--links-preview"],
                   env=env, check=True, timeout=90)


def properties_preview(binary, sample, captures):
    cards = sample / "ergasis"
    cards.mkdir(parents=True)
    captures.mkdir(parents=True, exist_ok=True)
    (sample / "ergasis.yaml").write_text("""schema_version: 1
project: {name: Pixel Pilot, prefix: PX}
next_number: 2
tasks: {PX-001: ergasis/PX-001.yaml}
""", encoding="utf-8")
    (cards / "PX-001.yaml").write_text("""id: PX-001
caption: Task properties fixture
status: planned
type: feature
tags: [Onboarding, UI]
level: High
""", encoding="utf-8")
    env = dict(os.environ, QT_QUICK_BACKEND="software", QT_QPA_PLATFORM="offscreen")
    subprocess.run([str(binary), str(sample), str(captures), "--properties-preview"],
                   env=env, check=True, timeout=90)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="ergasis-desktop-test-") as directory:
        scratch = Path(directory).resolve()
        mode = sys.argv[2] if len(sys.argv) > 2 else None
        if mode == "--model-only":
            run(Path(sys.argv[1]).resolve(), scratch / "model", scratch / "shots", model=True)
            sys.exit(0)
        startup = mode == "--startup"
        captures = Path(mode).resolve() if mode and not startup else scratch / "captures"
        binary = Path(sys.argv[1]).resolve()
        if mode in ("--diff-preview", "--review-preview", "--review-project"):
            captures = Path(sys.argv[3]).resolve()
            if mode == "--review-project" and (captures / "north").exists():
                sys.exit("Choose a new capture directory to preserve the existing north project.")
            diff_preview(binary, scratch / "review", captures, review=mode != "--diff-preview",
                         export_project=mode == "--review-project")
        elif mode == "--properties-preview":
            properties_preview(binary, scratch / "properties", Path(sys.argv[3]).resolve())
        else:
            run(binary, scratch / "legacy", captures, startup)
            if not startup:
                board_read(binary, scratch, captures)
                subprocess.run([str(binary), "--project-unread"], env=dict(os.environ, QT_QUICK_BACKEND="software"), check=True, timeout=90)
                links_preview(binary, scratch / "links", captures)
                from test_board_scroll import run as run_board_scroll
                run_board_scroll(binary, captures / "board-scroll")
                run_board_scroll(binary, captures / "board-planning-scroll", "--board-planning-scroll")
                from test_board_planning import run as run_board_planning
                run_board_planning(binary, captures / "board-planning")

                from test_workspace_shell import run as run_workspace_shell
                run_workspace_shell(binary, captures)
                from test_workspace_headers import run as run_workspace_headers
                run_workspace_headers(binary, captures)
                from test_workspace_changes_table import run as run_workspace_changes_table
                run_workspace_changes_table(binary, captures)
                from test_workspace_table_read import run as run_workspace_table_read
                run_workspace_table_read(binary, captures)
                from test_gallery import run as run_gallery
                cli = binary.with_name("ergasis-cli" + binary.suffix)
                run_gallery(cli, binary, captures, captures)
                from test_report import run as run_report
                run_report(cli, binary, captures, captures / "reports")
