#!/usr/bin/env python3
"""Check macOS package publication and the old installation's launch path."""
import os
from pathlib import Path
import subprocess
import tempfile
import time
import unittest


SOURCE = Path(__file__).resolve().parents[1]
PUBLISH = SOURCE / "publish-macos-bundle.cmake"
OPEN = SOURCE.parent / "project-structure/scripts/open-ergasis.sh"


class MacOSInstallTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        (self.root / "bin").mkdir()
        (self.root / "ergasis.app").mkdir()
        (self.root / "ergasis.app/version").write_text("legacy")
        (self.root / "bin/ergasis-cli").write_text("legacy")

    def stage_package(self, version):
        stage = self.root / (".stage-" + version)
        (stage / "ergasis.app").mkdir(parents=True)
        (stage / "ergasis.app/version").write_text(version)
        (stage / "bin").mkdir()
        (stage / "bin/ergasis-cli").write_text(version)
        return stage

    def publish_command(self, stage):
        return ["cmake", f"-Dergasis_install_prefix={self.root}",
                f"-DCMAKE_INSTALL_PREFIX={stage}", "-P", str(PUBLISH)]

    def publish(self, version, fail=False):
        stage = self.stage_package(version)
        bin_dir = self.root / "bin"
        if fail:
            bin_dir.chmod(0o555)
        try:
            result = subprocess.run(
                self.publish_command(stage),
                capture_output=True, text=True,
                env=dict(os.environ, DESTDIR=""),
            )
        finally:
            bin_dir.chmod(0o755)
        self.assertEqual(result.returncode != 0, fail, result.stderr)
        self.assertEqual((self.root / "ergasis.app/version").read_text(), "legacy")
        if not fail:
            self.assertFalse(stage.exists())

    def test_package_pair_survives_failed_migration_and_reinstall(self):
        self.publish("failed-migration", fail=True)
        self.assertFalse((self.root / "Ergazis.app").exists())
        self.assertEqual((self.root / "bin/ergasis-cli").read_text(), "legacy")

        self.publish("first")
        self.publish("second")
        self.publish("failed-update", fail=True)
        self.assertEqual((self.root / "Ergazis.app/version").read_text(), "second")
        self.assertEqual((self.root / "bin/ergasis-cli").read_text(), "second")

    def test_concurrent_installers_share_a_persistent_prefix_lock(self):
        first = self.stage_package("concurrent-a")
        second = self.stage_package("concurrent-b")
        lock = self.root / ".ergasis-install.lock"
        ready = self.root / "lock-ready"
        release = self.root / "lock-release"
        holder_script = self.root / "hold-lock.cmake"
        holder_script.write_text(
            'file(LOCK "${lock}" GUARD PROCESS)\n'
            'file(WRITE "${ready}" "")\n'
            'while(NOT EXISTS "${release}")\n'
            '    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 0.05)\n'
            'endwhile()\n'
        )
        env = dict(os.environ, DESTDIR="")
        holder = subprocess.Popen(
            ["cmake", f"-Dlock={lock}", f"-Dready={ready}",
             f"-Drelease={release}", "-P", str(holder_script)], env=env,
        )
        publishers = []
        try:
            deadline = time.monotonic() + 10
            while not ready.exists() and time.monotonic() < deadline:
                self.assertIsNone(holder.poll())
                time.sleep(0.05)
            self.assertTrue(ready.exists())
            lock_inode = lock.stat().st_ino

            for stage in (first, second):
                publishers.append(subprocess.Popen(
                    self.publish_command(stage), env=env,
                    stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                ))
            time.sleep(0.25)
            self.assertTrue(all(process.poll() is None for process in publishers))
            self.assertFalse((self.root / "Ergazis.app").exists())
            self.assertEqual((self.root / "bin/ergasis-cli").read_text(), "legacy")
            release.touch()
            self.assertEqual(holder.wait(timeout=10), 0)
            for process in publishers:
                stdout, stderr = process.communicate(timeout=10)
                self.assertEqual(process.returncode, 0, (stdout, stderr))
        finally:
            release.touch()
            for process in [holder, *publishers]:
                if process.poll() is None:
                    process.kill()
                process.communicate()

        version = (self.root / "Ergazis.app/version").read_text()
        self.assertIn(version, ("concurrent-a", "concurrent-b"))
        self.assertEqual((self.root / "bin/ergasis-cli").read_text(), version)
        self.assertEqual((self.root / "ergasis.app/version").read_text(), "legacy")
        self.assertFalse(first.exists())
        self.assertFalse(second.exists())
        self.assertEqual(lock.stat().st_ino, lock_inode)

    def test_opener_prefers_new_bundle_but_accepts_legacy_and_override(self):
        install = self.root / ".codex/skills/project-structure/.bin"
        install.mkdir(parents=True)
        stub = self.root / "bin/open"
        stub.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
        stub.chmod(0o755)
        env = dict(os.environ, HOME=str(self.root),
                   PATH=f"{stub.parent}:{os.environ['PATH']}")
        env.pop("ERGASIS_APP", None)
        legacy = install / "ergasis.app"
        current = install / "Ergazis.app"
        override = self.root / "custom.app"
        legacy.mkdir()

        def bundle():
            result = subprocess.run(["sh", str(OPEN)], env=env,
                                    check=True, capture_output=True, text=True)
            return Path(result.stdout.splitlines()[-1])

        self.assertEqual(bundle(), legacy)
        current.mkdir()
        self.assertEqual(bundle(), current)
        override.mkdir()
        env["ERGASIS_APP"] = str(override)
        self.assertEqual(bundle(), override)


if __name__ == "__main__":
    unittest.main()
