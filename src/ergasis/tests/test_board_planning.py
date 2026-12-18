#!/usr/bin/env python3
"""Real mouse gestures in a disposable board."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run(binary: Path, captures: Path):
    captures.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ergasis-planning-") as directory:
        sample = Path(directory).resolve()
        cards = sample / "ergasis"
        cards.mkdir()
        index = "schema_version: 1\nproject: {name: Planning, prefix: PD}\nnext_number: 9\ntasks:\n"
        for number, status in enumerate(("backlog", "backlog", "backlog", "in_progress", "in_review", "backlog", "planned", "backlog"), 1):
            key = f"PD-{number:03}"
            index += f"  {key}: ergasis/{key}.yaml\n"
            content = f"id: {key}\ncaption: Task {key}\nstatus: {status}\n"
            if number == 6:
                content += "links: {blocked_reason: Waiting for input}\n"
            (cards / f"{key}.yaml").write_text(content, encoding="utf-8")
        (sample / "ergasis.yaml").write_text(index, encoding="utf-8")
        env = dict(os.environ, QT_QUICK_BACKEND="software", QT_QPA_PLATFORM="offscreen")
        subprocess.run([str(binary), str(sample), str(captures), "--board-planning"],
                       env=env, check=True, timeout=120)
        cli = binary.with_name("ergasis-cli")
        found = json.loads(subprocess.check_output(
            [str(cli), "--project", str(sample), "find", "--status", "planned"], env=env))
        assert {task["id"] for task in found} == {"PD-001", "PD-002", "PD-003", "PD-007", "PD-008"}
        empty = sample / "empty"
        empty_cards = empty / "ergasis"
        empty_cards.mkdir(parents=True)
        (empty / "ergasis.yaml").write_text(
            "schema_version: 1\nproject: {name: Empty, prefix: EP}\nnext_number: 3\ntasks:\n"
            "  EP-001: ergasis/EP-001.yaml\n  EP-002: ergasis/EP-002.yaml\n")
        (empty_cards / "EP-001.yaml").write_text("id: EP-001\ncaption: Last backlog\nstatus: backlog\n")
        (empty_cards / "EP-002.yaml").write_text("id: EP-002\ncaption: Another status\nstatus: in_progress\n")
        subprocess.run([str(binary), str(empty), str(captures), "--board-planning-empty"],
                       env=env, check=True, timeout=60)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
