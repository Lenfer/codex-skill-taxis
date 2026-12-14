import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "project-structure/scripts/cleanup.py"


class CleanupTest(unittest.TestCase):
    def test_project_and_chat_references_protect_only_linked_objects(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "project"
            root.mkdir()
            subprocess.run(["git", "init", "-q", root], check=True)
            files = {
                ".gitignore": "/_work/\n/_outputs/\n/_reports/\n/src/**/_tmp/\n",
                "README.md": "[Report](_outputs/report%20folder/report.md)\n",
                "_outputs/report folder/report.md": "[Data](../../_work/linked/data.csv)\n",
                "_outputs/chat/notes.md": "[Input](../../_work/chat-input/data.csv)\n",
                "_work/linked/data.csv": "1,2,3",
                "_work/chat-input/data.csv": "1,2,3",
                "_work/orphan/data.csv": "1,2,3",
                "_work/repo/.git": "gitdir: somewhere",
                "_work/forced.txt": "tracked sample",
                "_work/recent/note.md": "[Input](../recent-input/data.csv)",
                "_work/recent-input/data.csv": "1,2,3",
                "src/empty-component/_tmp/cache.bin": "generated",
            }
            for name, contents in files.items():
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(contents, encoding="utf-8")
            (root / "_work/link").symlink_to(Path(temporary) / "missing")
            subprocess.run(["git", "-C", root, "add", "-f", "_work/forced.txt"], check=True)
            old = time.time() - 21 * 86400
            for path in root.rglob("*"):
                if ".git" not in path.relative_to(root).parts:
                    os.utime(path, (old, old), follow_symlinks=False)
            (root / "_work/recent/note.md").touch()

            def scan(*options):
                output = subprocess.check_output([sys.executable, SCRIPT, root, *options])
                return {item["path"]: item for item in json.loads(output)["entries"]}

            first = scan()
            self.assertEqual(first["_work/orphan"]["status"], "review")
            self.assertEqual(first["_outputs/chat"]["status"], "review")

            evidence = Path(temporary) / "chat.json"
            evidence.write_text(json.dumps({
                "coverage": "checked",
                "notes": ["One fixture chat checked."],
                "references": [{"path": "/original/_outputs/chat/notes.md", "chat_id": "fixture"}],
            }), encoding="utf-8")
            options = ["--chat-evidence", evidence, "--reference-root", "/original", "--record"]
            second = scan(*options)
            self.assertEqual(second["_work/orphan"]["status"], "propose")
            self.assertEqual(second["src/empty-component/_tmp/cache.bin"]["status"], "propose")
            self.assertEqual(second["_work/recent"]["status"], "recent")
            for path in (
                "_outputs/report folder", "_work/linked", "_outputs/chat", "_work/chat-input",
                "_work/recent-input", "_work/repo", "_work/link", "_work/forced.txt",
            ):
                self.assertEqual(second[path]["status"], "keep", path)
            self.assertEqual(second["_outputs/chat"]["evidence"][0]["source"], "fixture")
            self.assertEqual(second, scan(*options))
            self.assertEqual(len(list((root / "_reports/taxis-cleanup").glob("*.json"))), 2)
            self.assertEqual((root / "_work/orphan/data.csv").read_text(), "1,2,3")


if __name__ == "__main__":
    unittest.main()
