"""Connect Memory Beacon from the root of a new Taxis repository."""
import argparse
import os
from pathlib import Path
import subprocess
import sys


def git(*args):
    return subprocess.check_output(["git", *args], text=True).strip()


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def preflight():
    require(Path(git("rev-parse", "--show-toplevel")).resolve() == Path.cwd(),
            "Run from the project Git root")
    for name, expected in ((".bin/beacon", 1), (".bin/probe", 0), ("src/.bin/beacon", 0)):
        result = subprocess.run(["git", "check-ignore", "--no-index", "-q", "--", name])
        require(result.returncode == expected, f"Check Taxis .gitignore rules for {name}")

    multiple = git("worktree", "list", "--porcelain").count("worktree ") > 1
    if multiple:
        require(git("config", "--bool", "--default", "false", "extensions.worktreeConfig") == "true",
                "Multiple worktrees require worktree-specific Git configuration")
    hooks = subprocess.run(["git", "config", "--get", "core.hooksPath"],
                           capture_output=True, text=True)
    require(hooks.returncode == 1 or (hooks.returncode == 0 and hooks.stdout.strip() == ".githooks"),
            "Review existing core.hooksPath before connecting Beacon")
    managed = Path(".githooks")
    require(not managed.is_symlink(), "Review symlinked .githooks")
    for folder in (Path(git("rev-parse", "--git-path", "hooks")), managed):
        if folder.is_dir():
            for path in folder.iterdir():
                if path == managed / "pre-commit" or path.name.endswith(".sample"):
                    continue
                require(not (path.is_file() and os.access(path, os.X_OK)),
                        f"Review existing hook {path} before connecting Beacon")
    return multiple


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", help="Beacon project ID")
    parser.add_argument("--installer", type=Path,
                        default=Path.home() / "_work/.general/codex-skill-memory-beacon/install.py")
    args = parser.parse_args()
    multiple = preflight()
    install = [sys.executable, str(args.installer), "."]
    subprocess.run([*install, "--scan"], check=True)
    layout = [] if Path("memory/beacon.json").exists() else [
        "--source-dir", "eisodos", "--decision-dir", "memory/decisions"]
    subprocess.run([*install, "--apply", "--project", args.project, *layout], check=True)
    env = Path(git("rev-parse", "--absolute-git-dir")) / "beacon-venv"
    python = env / "bin/python"
    if not python.is_file():
        subprocess.run([sys.executable, "-m", "venv", str(env)], check=True)
    subprocess.run([str(python), "-m", "pip", "install", "--disable-pip-version-check",
                    "-r", "memory/beacon-requirements.txt"], check=True)
    if multiple:
        subprocess.run(["git", "config", "--worktree", "core.hooksPath", ".githooks"], check=True)
    else:
        subprocess.run(["./.bin/beacon", "setup"], check=True)
    subprocess.run(["./.bin/beacon", "start"], check=True)


if __name__ == "__main__":
    main()
