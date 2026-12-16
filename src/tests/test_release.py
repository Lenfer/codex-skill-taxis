"""Exercise the release script with real Git objects and a local stand-in for gh."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "src/deploy/publish_ergasis.sh"
TAG = "v1.2.3"
PACKAGES = {
    "ergasis-macos-arm64": "ergasis-macos-arm64.tar.gz",
    "ergasis-windows-x64": "ergasis-windows-x64.tar.gz",
    "ergasis-linux-x64": "ergasis_1.2.3_amd64.deb",
}


class ReleaseTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.env = {
            "PATH": str(self.root) + os.pathsep + os.environ["PATH"],
            "HOME": tmp.name, "TMPDIR": tmp.name, "GITHUB_REF_NAME": TAG,
            "GITHUB_REPOSITORY": "example/ergasis",
            "GIT_COMMITTER_NAME": "Test", "GIT_COMMITTER_EMAIL": "test@example.invalid",
        }
        self.git("init", "-q")
        # Reuse the checked-out history without creating commits or touching project tags.
        self.git("fetch", "-q", "--no-tags", "--depth=2", str(ROOT), "HEAD")
        self.git("update-ref", "HEAD", "FETCH_HEAD")
        self.git("update-ref", "refs/remotes/origin/master", "HEAD")
        self.env["GITHUB_SHA"] = self.git("rev-parse", "HEAD")
        self.git("tag", "-a", TAG, "-m", "Release notes")
        self.env["REMOTE_SHA"] = self.git("rev-parse", "refs/tags/" + TAG)
        for folder, name in PACKAGES.items():
            path = self.root / "artifacts" / folder
            path.mkdir(parents=True)
            (path / name).write_bytes(folder.encode())
        self.deb = self.root / "artifacts/ergasis-linux-x64/ergasis_1.2.3_amd64.deb"
        (self.deb.parent / "unexpected.deb").write_bytes(b"ignore")
        self.log = self.root / "release.json"
        stub = self.root / "gh"
        stub.write_text("""#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
if sys.argv[1] == 'api':
    assert sys.argv[2:] == ['repos/example/ergasis/git/ref/tags/v1.2.3', '--jq', '.object.sha']
    if os.environ.get('API_ERROR'):
        sys.exit(1)
    print(os.environ['REMOTE_SHA'])
else:
    Path('release.json').write_text(json.dumps(sys.argv[1:]))
""")
        stub.chmod(0o755)

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=self.root, env=self.env, text=True).strip()

    def publish(self, expected_error=None, **env):
        result = subprocess.run(["bash", SCRIPT], cwd=self.root, env={**self.env, **env},
                                text=True, capture_output=True, timeout=15)
        if expected_error is not None:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(expected_error, result.stderr)
            self.assertFalse(self.log.exists())
            return
        self.assertEqual(result.returncode, 0, result.stderr)
        args = json.loads(self.log.read_text())
        self.assertEqual(args[:7], ["release", "create", TAG, "--verify-tag", "--title",
                                    "Ergasis " + TAG, "--notes-from-tag"])
        assets = [Path(path) for path in args[7:]]
        self.assertCountEqual([p.name for p in assets], [*PACKAGES.values(), "SHA256SUMS"])
        for path in assets:
            if path.name == "SHA256SUMS":
                expected = [hashlib.sha256(folder.encode()).hexdigest() + "  " + name
                            for folder, name in PACKAGES.items()]
                self.assertCountEqual(path.read_text().splitlines(), expected)
            else:
                self.assertEqual(PACKAGES[path.read_text()], path.name)

    def test_annotated(self):
        self.assertNotEqual(self.env["REMOTE_SHA"], self.env["GITHUB_SHA"])
        self.publish()

    def test_lightweight(self):
        self.git("tag", "-f", TAG, "HEAD")
        self.publish(REMOTE_SHA=self.env["GITHUB_SHA"])

    def test_tag_guards(self):
        self.publish("Invalid release tag", GITHUB_REF_NAME=TAG + "-rc.1")
        self.publish("Tag does not match", GITHUB_SHA="0" * 40)
        self.publish("Remote tag changed", REMOTE_SHA=self.env["GITHUB_SHA"])
        self.publish("", API_ERROR="1")
        self.publish("", GITHUB_REF_NAME="v9.9.9")
        self.git("update-ref", "refs/remotes/origin/master", "HEAD^")
        self.publish("not on master")

    def test_package_guards(self):
        archive = self.root / "artifacts/ergasis-macos-arm64/ergasis-macos-arm64.tar.gz"
        original = archive.read_bytes()
        archive.write_bytes(b"")
        self.publish("Missing or empty package")
        archive.write_bytes(original)
        self.deb.rename(self.deb.with_name("ergasis_1.2.4_amd64.deb"))
        self.publish("Missing or empty package")
        self.deb.touch()
        self.publish("Missing or empty package")


if __name__ == "__main__":
    unittest.main()
