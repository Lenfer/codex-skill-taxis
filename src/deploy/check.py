"""Check the skill entry point and the baseline repository ignore rules."""

from pathlib import Path
from subprocess import run


ROOT = Path(__file__).resolve().parents[2]


def check_ignore(path: str, *, expected: bool) -> None:
    result = run(["git", "check-ignore", "--no-index", "--quiet", "--", path], cwd=ROOT)
    if result.returncode != (0 if expected else 1):
        raise SystemExit(f"Unexpected Git ignore status for {path}: {result.returncode}")


def main() -> None:
    ignored_paths = (
        ".bin/probe", ".bin/beacon.tmp", "src/.bin/beacon", "src/api/.bin/probe", "_outputs/probe", "_reports/probe",
        "_research/probe", "_work/probe", "src/_dist/probe", "src/api/_tmp/probe",
        "src/api/node_modules/probe", "src/api/.env", "src/api/.env.local",
    )
    visible_paths = (
        ".bin/beacon", "README.md", "AGENTS.md", "eisodos/project-brief.md", "memory/README.md",
        "src/api/.env.example", "src/api/.env.local.example", "src/deploy/check.py",
    )
    for path in ignored_paths:
        check_ignore(path, expected=True)
    for path in visible_paths:
        check_ignore(path, expected=False)

    source = ROOT / "src/project-structure/SKILL.md"
    entry = ROOT / ".agents/skills/project-structure/SKILL.md"
    if not entry.is_file() or entry.resolve() != source.resolve():
        raise SystemExit("The Codex skill entry point does not resolve to its source.")
    metadata = source.read_text(encoding="utf-8").split("---\n", 2)
    if len(metadata) != 3 or "name: project-structure\n" not in metadata[1]:
        raise SystemExit("Missing or invalid project-structure front matter.")
    print("Skill entry point and Git ignore rules passed.")


if __name__ == "__main__":
    main()
