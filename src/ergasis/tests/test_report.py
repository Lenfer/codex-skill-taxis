"""Review reports, immutable history and native decisions on disposable data."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(cli, smoke, captures, output):
    output.mkdir(exist_ok=True, parents=True)
    repo = Path(__file__).resolve().parents[3]
    original = repo / "ergasis/TX-018.yaml"
    before = original.read_bytes()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        cards = root / "ergasis"
        cards.mkdir()
        index = root / "ergasis.yaml"

        def board(prefix, key):
            index.write_text(f"schema_version: 1\nproject: {{name: Test, prefix: {prefix}}}\n"
                             f"next_number: 25\ntasks:\n  {key}: ergasis/{key}.yaml\n")

        def native(mode):
            subprocess.run([smoke, root, output, "--gallery-" + mode], check=True, timeout=90,
                           env=dict(os.environ, QT_QUICK_BACKEND="software", ERGASIS_REDUCED_MOTION="1"))

        board("TX", "TX-018")
        copy = cards / original.name
        copy.write_bytes(before)
        shutil.copytree(repo / "design/assets", root / "design/assets")
        shutil.copyfile(repo / "README.md", root / "README.md")
        native("legacy")
        assert before == original.read_bytes() == copy.read_bytes()
        copy.unlink()
        board("QA", "QA-024")
        task = cards / "QA-024.yaml"
        task.write_text("id: QA-024\ncaption: Логотипы «Фаланга»\ntype: task\nstatus: in_progress\n")
        logo = "design/assets/taxis-phalanx-readme.png"
        shutil.copyfile(captures / "links-left-1024.png", root / "left.png")
        shutil.copyfile(captures / "links-right-1024.png", root / "right.png")

        def command(action, *args, ok=True):
            result = subprocess.run([cli, "--project", root, action, "QA-024", *args],
                                    capture_output=True, timeout=20)
            assert (result.returncode == 0) == ok, (args, result.stderr)
            if ok:
                return json.loads(result.stdout)
            return result.stderr

        def request(text, *args, ok=True):
            return command("request-review", "--summary", text, "--file", logo, *args, ok=ok)

        initial = task.read_bytes()
        # A unique result PNG pushes four maximum-size captures over the combined limit.
        padded = root / "large.png"
        shutil.copyfile(root / "left.png", padded)
        with padded.open("ab") as stream:
            stream.truncate(16 * 1024 * 1024)
        error = request(f"![logo]({logo})", *(["--screenshot", padded.name, "--caption", "frame"] * 4), ok=False)
        assert b"Review images exceed 64 MiB." in error, error
        assert task.read_bytes() == initial
        for ref in ("file:///etc/a.png", "https://invalid.example/a.png", "../a.png",
                    "not-listed.png", "screenshot:1", "screenshot:0", ""):
            request(f"![x]({ref})", ok=False)
            assert task.read_bytes() == initial
        request(f"![x]({logo})\n![again]({logo})", ok=False)
        request("![wrong](screenshot:1)", "--screenshot", "left.png", "--caption", "right", ok=False)
        assert task.read_bytes() == initial
        example = "    ![literal](file:///a.png)\n~~~\n![x](https://invalid.example/a.png)\n~~~"
        request(example)
        assert command("show", "--section", "reviews", "--round", "1")["summary"] == example
        command("comment", "--body", "Покажите применение знака")
        command("return-to-work", "--round", "1", "--note", "Добавить снимки")
        returned = task.read_bytes()
        request("![middle](screenshot:2)", "--screenshot", "left.png", "--caption", "first",
                "--screenshot", "right.png", "--caption", "middle",
                "--screenshot", "readme.png", "--caption", "last")
        native("mixed")
        for shot in command("show", "--section", "reviews", "--round", "2")["screenshots"]:
            (root / shot["path"]).unlink()
        task.write_bytes(returned)
        summary = ("# Два логотипа «Фаланги»\n**TAXIS** в README\n"
                   "![Знак для README](readme.png)\n"
                   "Кнопка проекта в запущенном приложении\n![Доска](screenshot:1)\n"
                   "## Проверки и ограничения\n- macOS\n- Windows и Linux не проверяли\n"
                   "<img src='file:///missing'> [link](https://invalid.example)")
        request(summary, "--file", "readme.png", "--screenshot", "left.png", "--caption", "Доска",
                "--screenshot", "right.png", "--caption", "Дополнительный вид")
        saved = task.read_bytes()
        for old, new in [(b"markdown-v1", b"markdown-v2"), (b"report_format:", b"other:"),
                         (b"report_sha256:", b"other:"), (b"**TAXIS**", b"**changed**")]:
            assert old in saved
            task.write_bytes(saved.replace(old, new))
            command("approve", "--round", "2", ok=False)
        task.write_bytes(saved)
        native("report")
        assert command("show", "--section", "reviews", "--round", "2")["state"] == "accepted"
        native("accepted")
        assert original.read_bytes() == before
    print("PASS TX-018 read-only, Markdown, references, tampering, discussion, return and approval")


if __name__ == "__main__":
    run(*(Path(arg).resolve() for arg in sys.argv[1:]))
