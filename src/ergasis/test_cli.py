#!/usr/bin/env python3
"""Exercise the built Ergasis CLI and staged-snapshot hook on disposable projects."""
from collections import Counter
import base64
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def main(binary, root):
    project = root / "project with spaces"
    project.mkdir()
    (project / "ergasis").mkdir()
    index = project / "ergasis.yaml"
    index.write_text("schema_version: 1\nproject: {name: Test, prefix: T}\nnext_number: 1\ntasks: {}\n")
    subprocess.run(["git", "init", "-q", "-b", "feature/work", str(project)], check=True)
    result = project / "result.md"
    result.write_text("version one")
    env = dict(os.environ, ERGASIS_CLI=str(binary), XDG_DATA_HOME=str(root / "data"))

    def cli(*args, ok=True, cwd=None):
        argv = [str(binary)]
        if cwd is None:
            argv.extend(["--project", str(project)])
        proc = subprocess.run([*argv, *args], cwd=cwd, capture_output=True, env=env)
        assert (proc.returncode == 0) == ok, (args, proc.stdout, proc.stderr)
        return json.loads(proc.stdout or proc.stderr)

    index_before = index.read_bytes()
    for classification in (
        (), ("--tag", "cli"), ("--type", " "), ("--type", "story", "--tag", "cli"),
        ("--type", "task", "--type", "bug"),
    ):
        cli("create", "--caption", "Invalid", "--description", "Invalid classification", *classification, ok=False)
    assert index.read_bytes() == index_before and not list((project / "ergasis").iterdir())

    description = "d" * 700 + "needle"
    created = cli("create", "--caption", "First", "--description", description,
                  "--type", "feature", "--tag", " cli ", "--tag", "storage", "--tag", "cli")
    a = created["id"]
    assert created["type"] == "feature" and created["tags"] == ["cli", "storage"]
    untagged = cli("create", "--caption", "Dependency", "--description", "Second", "--type", "bug")
    b = untagged["id"]
    assert untagged["type"] == "bug" and cli("show", b, "--full").get("tags", []) == []
    assert a != b
    assert cli("check")["ok"]
    card_file = project / "ergasis" / f"{a}.yaml"
    valid_card = card_file.read_bytes()
    invalid_card = valid_card.replace(b"type: feature", b"type: story")
    assert invalid_card != valid_card
    card_file.write_bytes(invalid_card)
    assert "type" in {error["field"] for error in cli("check", ok=False)["errors"]}
    card_file.write_bytes(valid_card)
    # A literal option-like caption is data when it follows a value-taking option.
    cli("update", b, "--caption", "--project")
    assert cli("show", b)["caption"] == "--project"
    cli("update", b, "--caption", "Dependency")
    assert cli("find", "needle", cwd=project / "ergasis")[0]["id"] == a
    brief = cli("show", a)
    assert brief["description_truncated"] and len(brief["description"]) == 600
    assert cli("show", a, "--section", "description") == description
    full = cli("show", a, "--full")
    assert full["description"] == description and full["type"] == "feature" and full["tags"] == ["cli", "storage"]
    cli("update", a, "--type", "story", ok=False)
    assert cli("show", a)["revision"] == brief["revision"]
    cli("update", a, "--tag", "")
    assert cli("show", a, "--full")["tags"] == []
    cli("show", a, "--section", "reviews", "--full", ok=False)
    cli("update", a, "--executor", "agent-1", "--result", "Assessment")
    assert cli("find", "--executor", "agent-1")[0]["id"] == a
    assert cli("show", a, "--section", "assignment")["result"] == "Assessment"
    cli("update", a, "--caption", "Wrong", "--revision", brief["revision"], ok=False)
    cli("comment", a, "--body", "hello")
    note = cli("show", a, "--section", "comments")[0]
    cli("comment", a, "--body", "reply", "--reply-to", note["id"])
    assert cli("show", a, "--section", "comments")[1]["reply_to"] == note["id"]
    before_links = (card_file.read_bytes(), (project / "ergasis" / f"{b}.yaml").read_bytes())
    cli("update", a, "--revision", brief["revision"], "--relation", "add_dependency", "--other", b, ok=False)
    assert before_links == (card_file.read_bytes(), (project / "ergasis" / f"{b}.yaml").read_bytes())
    cli("update", a, "--relation", "add_dependency", "--other", b)
    assert cli("show", a)["visible_status"] == "blocked"
    cli("start", a, "--branch", "feature/work", ok=False)
    cli("update", a, "--relation", "remove_dependency", "--other", b)
    cli("start", a, "--branch", "missing", ok=False)
    cli("start", a, "--branch", "feature/work")
    cli("request-review", a, "--summary", "v1", "--file", "result.md")
    result.write_text("version two")
    cli("approve", a, "--round", "1", ok=False)
    cli("return-to-work", a, "--round", "1", "--note", "Fix item")
    cli("request-review", a, "--summary", "v2", "--file", "result.md")
    cli("approve", a, "--round", "1", ok=False)
    cli("update", a, "--relation", "add_dependency", "--other", b)
    cli("approve", a, "--round", "2", ok=False)
    assert cli("show", a)["visible_status"] == "blocked"
    cli("update", a, "--relation", "remove_dependency", "--other", b)
    cli("approve", a, "--round", "2")
    assert cli("show", a, "--section", "reviews", "--round", "2")["state"] == "accepted"
    assert cli("show", a, "--section", "history")[-1]["action"] == "review_accepted"
    assert cli("show", a)["status"] == "completed"
    second = project / f"ergasis/{b}.yaml"
    with second.open("a") as f:
        f.write("\nattachments: [result.md]\n")
    assert base64.b64decode(cli("show", b, "--attachment", "result.md")["content"]) == result.read_bytes()
    cli("show", b, "--attachment", "ergasis.yaml", ok=False)

    orphan = project / "ergasis/T-3.yaml"
    orphan.write_text(f"id: T-3\ncaption: Orphan\nstatus: backlog\ndescription: Recovered\nlinks: {{parent: {a}}}\n"
                      "meta: {history: [{actor: AI, action: created, at: '2026-12-14T09:10:00Z'}]}\n")
    index_bytes = index.read_bytes()
    plan = cli("sync")
    assert plan["ok"] and len(plan["repairs"]) == 2 and index.read_bytes() == index_bytes
    cli("check", ok=False)
    assert cli("sync", "--apply")["ok"] and cli("check")["ok"]
    assert cli("show", a)["links"]["children"]["ids"] == ["T-3"]
    assert "type" not in cli("show", "T-3")
    assert cli("update", "T-3", "--caption", "Orphan")["caption"] == "Orphan"

    # Reading old minimal cards remains possible. The validator explains missing required fields.
    original = orphan.read_bytes()
    orphan.write_text("id: T-3\ncaption: Legacy\nstatus: backlog\n")
    assert cli("show", "T-3")["caption"] == "Legacy"
    assert {"description", "meta.history"} <= {err["field"] for err in cli("check", ok=False)["errors"]}
    orphan.write_bytes(original)
    # A cycle must prevent every repair, including an otherwise recoverable missing backlink.
    orphan.write_bytes(original.replace(b"parent: T-1", b"parent: T-3"))
    cyclic_bytes = orphan.read_bytes()
    broken_plan = cli("sync", "--apply", ok=False)
    assert broken_plan["errors"] and orphan.read_bytes() == cyclic_bytes
    orphan.write_bytes(original)
    classified = cli("update", "T-3", "--type", "task", "--tag", "storage")
    assert classified["type"] == "task" and classified["tags"] == ["storage"]

    # A manual block and two dependencies lift separately without erasing the saved plan (C2).
    owner = cli("create", "--caption", "Owner work", "--description", "Owner task", "--type", "epic",
                "--tag", "workflow", "--actor", "Владелец")["id"]
    child = cli("create", "--caption", "Analysis", "--description", "Assigned work", "--type", "task", "--tag", "workflow")["id"]
    cli("update", owner, "--status", "planned")
    cli("update", owner, "--relation", "add_dependency", "--other", b)
    cli("update", owner, "--relation", "add_dependency", "--other", child)
    cli("update", owner, "--blocked-reason", "Access required")
    cli("update", owner, "--relation", "remove_dependency", "--other", b)
    assert cli("show", owner)["visible_status"] == "blocked"
    cli("update", owner, "--blocked-reason", "")
    assert cli("show", owner)["visible_status"] == "blocked"
    cli("update", owner, "--relation", "remove_dependency", "--other", child)
    cli("update", owner, "--relation", "add_child", "--other", child)
    assert cli("show", owner)["visible_status"] == "planned"
    # An assigned child may stay in progress while the owner closes their own task (C7, C10).
    cli("update", child, "--executor", "analysis-agent", "--result", "Assessment ready")
    cli("start", child, "--branch", "feature/work")
    assert cli("find", "--executor", "analysis-agent")[0]["visible_status"] == "in_progress"
    cli("update", child, "--status", "completed", "--actor", "Владелец", ok=False)
    implementation = cli("create", "--caption", "Implementation", "--description", "Implement change",
                         "--type", "task", "--tag", "workflow")["id"]
    verification = cli("create", "--caption", "Verification", "--description", "Check change",
                       "--type", "task", "--tag", "workflow")["id"]
    for part, executor, result_note in (
        (implementation, "implementation-agent", "Implementation ready"),
        (verification, "verification-agent", "Verification ready"),
    ):
        cli("update", owner, "--relation", "add_child", "--other", part)
        cli("update", part, "--executor", executor, "--result", result_note)
        cli("start", part, "--branch", "feature/work")
    assert cli("find", "--executor", "implementation-agent")[0]["visible_status"] == "in_progress"
    for part in (child, implementation, verification):
        cli("request-review", part, "--summary", "Work ready", "--file", "result.md")
        cli("approve", part, "--round", "1")
    cli("update", owner, "--result", "Analysis, implementation, and verification accepted", "--actor", "Владелец")
    assert set(cli("show", owner)["links"]["children"]["ids"]) == {child, implementation, verification}
    assert cli("show", owner, "--section", "assignment")["result"].startswith("Analysis")
    cli("start", owner, "--branch", "feature/work")
    cli("update", owner, "--status", "completed", "--actor", "Владелец")
    assert cli("find", "Owner work")[0]["visible_status"] == "completed"

    # Stage a broken date, then correct the working file without refreshing the disposable index.
    hook = Path(__file__).resolve().parent / "hooks" / "pre-commit"
    original = orphan.read_bytes()
    orphan.write_bytes(original + b'\ndue_date: "2026-02-31"\n')
    subprocess.run(["git", "add", "."], cwd=project, check=True)
    orphan.write_bytes(original)
    rejected = subprocess.run([sys.executable, str(hook)], env=env, cwd=project, capture_output=True)
    assert rejected.returncode and b"due_date" in rejected.stdout, (rejected.stdout, rejected.stderr)
    subprocess.run(["git", "add", str(orphan.relative_to(project))],
                   cwd=project, check=True)
    accepted = subprocess.run([sys.executable, str(hook)], env=env, cwd=project, capture_output=True)
    assert accepted.returncode == 0, (accepted.stdout, accepted.stderr)
    # Seven independent folders intentionally reuse every public task ID.
    boards = []
    for board, count in enumerate([10, 15, 20, 25, 30, 35, 50]):
        directory = root / f"board-{board}"
        cards = directory / "ergasis"
        cards.mkdir(parents=True)
        lines = ["schema_version: 1", f"project: {{name: Board-{board}, prefix: T}}", f"next_number: {count+1}", "tasks:"]
        for number in range(1, count + 1):
            task_id = f"T-{number}"
            status = "in_progress" if number <= 8 else "in_review" if number == 9 else "planned"
            text = (f"id: {task_id}\ncaption: Item {number}\ndescription: board-marker-{board}\nstatus: {status}\n")
            if status == "in_review":
                text += "reviews: [{round: 1, state: pending, summary: pending}]\n"
            lines.append(f"  {task_id}: ergasis/{task_id}.yaml")
            (cards / f"{task_id}.yaml").write_text(text)
        (directory / "ergasis.yaml").write_text("\n".join(lines) + "\n")
        boards.append((directory, count))
    for board, (directory, count) in enumerate(boards):
        found = cli("find", cwd=directory)
        assert Counter(row["visible_status"] for row in found) == {
            "in_progress": 8, "in_review": 1, "planned": count - 9}
        assert all(row["description"] == f"board-marker-{board}" and "due_date" not in row for row in found)
        assert not cli("find", f"board-marker-{(board + 1) % len(boards)}", cwd=directory)
        assert [row["id"] for row in cli("find", "--status", "in_review", cwd=directory)] == ["T-9"]
    print("PASS seven projects with overlapping IDs, 10–50 active cards, eight in progress, isolated review/search")
    print("PASS CLI reading, revisions, comments, assignment, transitions, review, sync and staged snapshot")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="ergasis-cli-test-") as name:
        main(Path(sys.argv[1]).resolve(), Path(name))
