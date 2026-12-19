#!/usr/bin/env python3
"""TX-053: persistent project-wide read action in Table, actual external events."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def fixture(project, name, count, all_due=False):
    cards = project / "ergasis"
    cards.mkdir(parents=True)
    index = [f"schema_version: 1\nproject: {{name: {name}, prefix: RD}}", f"next_number: {count + 1}", "tasks:"]
    statuses = ("backlog", "planned", "in_progress", "blocked", "in_review")
    for number in range(1, count + 1):
        key = f"RD-{number:03}"
        index.append(f"  {key}: ergasis/{key}.yaml")
        status = "completed" if number == 4 else statuses[(number - 1) % len(statuses)]
        data = f"id: {key}\ncaption: Initial task {number}\nstatus: {status}\n"
        if all_due or number <= 35:
            data += f"due_date: 2027-{1 + (number - 1) // 28:02}-{1 + (number - 1) % 28:02}\n"
        (cards / f"{key}.yaml").write_text(data)
    (project / "ergasis.yaml").write_text("\n".join(index) + "\n")


def run(binary, captures):
    with tempfile.TemporaryDirectory(prefix="ergasis-table-read-") as directory:
        scratch = Path(directory).resolve()
        project = scratch / "primary"
        fixture(project, "Primary", 40)
        fixture(scratch / "other", "Other", 3, all_due=True)
        captures.mkdir(parents=True, exist_ok=True)
        for mode in ("--table-read", "--table-restart"):
            subprocess.run([str(binary), str(project), str(captures), mode],
                           env=dict(os.environ, QT_QUICK_BACKEND="software"), check=True, timeout=120)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
