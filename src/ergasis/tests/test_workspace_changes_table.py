#!/usr/bin/env python3
"""TX-052: real external task events with dated, undated and completed rows."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def run(binary, captures):
    with tempfile.TemporaryDirectory(prefix="ergasis-table-changes-") as directory:
        project = Path(directory).resolve()
        cards = project / "ergasis"
        cards.mkdir()
        captures.mkdir(parents=True, exist_ok=True)
        statuses = ("backlog", "planned", "in_progress", "completed", "in_review", "blocked")
        index = ["schema_version: 1", "project: {name: Changes, prefix: CH}", "next_number: 29", "tasks:"]
        for number in range(1, 29):
            key = f"CH-{number:03}"
            index.append(f"  {key}: ergasis/{key}.yaml")
            status = statuses[(number - 1) % len(statuses)]
            caption = f"Initial task {number}"
            if number == 2:
                caption += " with a long caption spanning two lines in narrow windows and preserving the whole task title"
            data = f"id: {key}\ncaption: {caption}\nstatus: {status}\n"
            if number < 25:
                data += f"due_date: 2027-01-{number:02}\n"
            (cards / f"{key}.yaml").write_text(data)
        (project / "ergasis.yaml").write_text("\n".join(index) + "\n")
        subprocess.run([str(binary), str(project), str(captures), "--workspace-changes-table"],
                       env=dict(os.environ, QT_QUICK_BACKEND="software"), check=True, timeout=120)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
