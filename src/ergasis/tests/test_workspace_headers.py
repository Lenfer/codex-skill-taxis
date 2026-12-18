#!/usr/bin/env python3
"""TX-051 fixtures for the shared header and live project count."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path


def run(binary, captures, stress=False):
    with tempfile.TemporaryDirectory(prefix="ergasis-headers-") as directory:
        sample = Path(directory).resolve()
        cards = sample / "ergasis"
        cards.mkdir()
        captures.mkdir(parents=True, exist_ok=True)
        entries = [
            ("backlog", "2027-01-01", "Match layout"),
            ("planned", "", "Match project"),
            ("in_progress", "2027-01-03", "Workspace navigation"),
            ("blocked", "2027-01-04", "Resolve dependencies"),
            ("in_review", "2027-01-05", "Review card"),
            ("planned", "2027-01-06", "Table controls"),
            ("backlog", "", "Header count"),
            ("completed", "2027-01-08", "Match completed"),
        ]
        if stress:
            entries.extend(("backlog", "", f"Stress task {i}") for i in range(9, 10001))
        index = ["schema_version: 1", "project: {name: Headers, prefix: HS}",
                 f"next_number: {len(entries) + 1}", "tasks:"]
        for i, (status, due, title) in enumerate(entries, 1):
            task = f"HS-{i:03}"
            index.append(f"  {task}: ergasis/{task}.yaml")
            data = f"id: {task}\ncaption: {title}\nstatus: {status}\n"
            if due:
                data += f"due_date: {due}\n"
            (cards / f"{task}.yaml").write_text(data)
        (sample / "ergasis.yaml").write_text("\n".join(index) + "\n")
        subprocess.run([str(binary), str(sample), str(captures), "--workspace-headers"],
                       env=dict(os.environ, QT_QUICK_BACKEND="software"), check=True,
                       timeout=360 if stress else 120)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), "--stress" in sys.argv[3:])
