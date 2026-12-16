"""Integration test with the shared template and a real Memory Beacon installer."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
TEMPLATE = Path.home() / "_work/.general/project-template"


@unittest.skipUnless(TEMPLATE.is_dir(), "Requires the local Taxis project template")
class BeaconTest(unittest.TestCase):
    def test_new_project(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp).resolve()
            shutil.copytree(TEMPLATE, root, dirs_exist_ok=True)
            skill = root / ".agents/skills/project-structure"
            shutil.copytree(ROOT / "src/project-structure", skill)

            def run(*args, ok=True):
                result = subprocess.run(args, cwd=root, capture_output=True, text=True)
                self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
                return result.stdout + result.stderr

            run("git", "init", "-b", "dev")
            setup = (sys.executable, str(skill / "scripts/setup_beacon.py"), "probe")
            hook = root / ".git/hooks/pre-push"
            hook.write_text("#!/bin/sh\nexit 0\n")
            hook.chmod(0o755)
            self.assertIn("existing hook", run(*setup, ok=False))
            self.assertFalse((root / "memory/beacon.json").exists())
            hook.unlink()
            run(*setup)
            summary = root / "memory/projects/probe/summary.md"
            summary.write_text("# Test handoff\n")
            config = root / "memory/beacon.json"
            saved = config.read_bytes()
            run(*setup)
            self.assertEqual(config.read_bytes(), saved)
            self.assertEqual(summary.read_text(), "# Test handoff\n")
            self.assertEqual(run("git", "ls-files"), "")
            self.assertEqual(run("git", "config", "core.hooksPath").strip(), ".githooks")
            run("./.bin/beacon", "session-start")
            run("git", "add", ".")
            run("git", "hook", "run", "pre-commit")
            run("git", "check-ignore", "--no-index", ".bin/other")
            run("git", "check-ignore", "--no-index", "src/.bin/beacon")
            run("git", "check-ignore", "--no-index", ".bin/beacon", ok=False)


if __name__ == "__main__":
    unittest.main()
