#!/usr/bin/env python3
"""TX050 shell fixture with equal dates, completed and undated rows."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def run(binary, captures):
    with tempfile.TemporaryDirectory(prefix="ergasis-workspace-") as directory:
        sample = Path(directory).resolve()
        cards = sample / "ergasis"
        cards.mkdir()
        captures.mkdir(parents=True, exist_ok=True)
        index = ["schema_version: 1", "project: {name: Workspace, prefix: WS}", "next_number: 5", "tasks:"]
        for i, (status, due, title) in enumerate([
            ("backlog", "2026-12-18", "First"),
            ("completed", "2026-12-18", "Completed"),
            ("in_progress", "2026-12-20", "Third"),
            ("planned", "", "Undated"),
        ], 1):
            task = f"WS-{i:03}"
            index.append(f"  {task}: ergasis/{task}.yaml")
            data = f"id: {task}\ncaption: {title}\nstatus: {status}\n"
            if due:
                data += f"due_date: {due}\n"
            (cards / f"{task}.yaml").write_text(data)
        (sample / "ergasis.yaml").write_text("\n".join(index) + "\n")
        subprocess.run([str(binary), str(sample), str(captures), "--workspace-shell"],
                       env=dict(os.environ, QT_QUICK_BACKEND="software"), check=True, timeout=90)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
