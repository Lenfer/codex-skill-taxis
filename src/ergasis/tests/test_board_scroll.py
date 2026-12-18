#!/usr/bin/env python3
"""Exercise independent board lane scrolling against disposable task data."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(binary: Path, captures: Path, mode="--board-scroll"):
    captures.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ergasis-scroll-") as directory:
        sample = Path(directory).resolve()
        cards = sample / "ergasis"
        cards.mkdir()
        index = "schema_version: 1\nproject: {name: Scroll, prefix: SC}\nnext_number: 201\ntasks:\n"
        for column, status in enumerate(("backlog", "planned", "in_progress", "blocked", "in_review")):
            for row in range(40):
                key = f"SC-{column * 40 + row + 1:03}"
                index += f"  {key}: ergasis/{key}.yaml\n"
                caption = f"Task {key}" + (" long title with multiple sentences and tag information" * 6 if row % 4 == 1 else " title")
                content = f"id: {key}\ncaption: {caption}\nstatus: {status if status != 'blocked' else 'planned'}\n"
                if status == "blocked":
                    content += "links: {blocked_reason: Waiting for input}\n"
                if row % 3 == 1:
                    content += "tags: [Onboarding, Documents, Planning, Development]\n"
                (cards / f"{key}.yaml").write_text(content, encoding="utf-8")
        (sample / "ergasis.yaml").write_text(index, encoding="utf-8")
        other = sample / "other"
        (other / "ergasis").mkdir(parents=True)
        other_index = "schema_version: 1\nproject: {name: Other, prefix: SC}\nnext_number: 201\ntasks:\n"
        # Same visible IDs and enough rows to scroll, without duplicating the large fixture.
        for row in (*range(1, 11), *range(36, 41)):
            key = f"SC-{row:03}"
            shutil.copyfile(cards / f"{key}.yaml", other / "ergasis" / f"{key}.yaml")
            other_index += f"  {key}: ergasis/{key}.yaml\n"
        (other / "ergasis.yaml").write_text(other_index, encoding="utf-8")
        env = dict(os.environ, QT_QUICK_BACKEND="software", QT_QPA_PLATFORM="offscreen")
        subprocess.run([str(binary), str(sample), str(captures), mode],
                       env=env, check=True, timeout=360)


if __name__ == "__main__":
    run(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), *sys.argv[3:])
