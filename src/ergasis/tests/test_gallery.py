"""Run the packaged CLI and native gallery against disposable copies of real captures."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run(cli, smoke, sources, output):
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        cards = root / "ergasis"
        cards.mkdir()
        task = cards / "QA-024.yaml"
        (root / "ergasis.yaml").write_text(
            "schema_version: 1\nproject: {name: Север, prefix: QA}\nnext_number: 25\ntasks:\n  QA-024: ergasis/QA-024.yaml\n")
        task.write_text("id: QA-024\ncaption: Связи задач на доске\ntype: feature\nstatus: in_progress\n")
        original = task.read_bytes()
        (root / "Card.qml").write_text("source")
        frames = [(sources / f"links-{side}-1024.png").read_bytes() for side in ("left", "right")]
        (root / "design.png").write_bytes(frames[0])
        captions = ["Левое меню · Родитель задачи", "Правое меню · Дочерние задачи"]
        summary = "Проверили переходы к родителю и дочерним задачам."

        def command(action, *args, ok=True):
            p = subprocess.run([cli, "--project", root, action, "QA-024", *args],
                               capture_output=True, timeout=20)
            assert (p.returncode == 0) == ok, (action, args, p.stdout, p.stderr)
            if ok:
                return json.loads(p.stdout)

        def request(*args, ok=True):
            command("request-review", "--summary", summary, "--file", "Card.qml", "--file", "design.png",
                    *args, ok=ok)

        def review(number):
            return command("show", "--section", "reviews", "--round", str(number))

        def native(mode):
            subprocess.run([smoke, root, output, mode], check=True, timeout=90,
                           env=dict(os.environ, QT_QUICK_BACKEND="software", ERGASIS_REDUCED_MOTION="1"))

        for args in [("--screenshot", "design.png"), ("--caption", "extra"),
                     ("--screenshot", "Card.qml", "--caption", "invalid"),
                     ("--screenshot", "../missing.png", "--caption", "missing")]:
            request(*args, ok=False)
        temp = root / "build.png"
        temp.write_bytes(b"broken")
        request("--screenshot", temp.name, "--caption", "bad", ok=False)
        with temp.open("wb") as stream:
            stream.truncate(16 * 1024 * 1024 + 1)
        request("--screenshot", temp.name, "--caption", "large", ok=False)
        assert task.read_bytes() == original
        temp.write_bytes(frames[0])
        request("--screenshot", "./design.png", "--caption", "alias", ok=False)
        request("--screenshot", temp.name, "--caption", "   ", ok=False)
        collision = cards / "QA-024" / "QA-024-round-1-1.png"
        collision.parent.mkdir()
        collision.write_bytes(b"other attachment")
        request("--screenshot", temp.name, "--caption", "collision", ok=False)
        assert collision.read_bytes() == b"other attachment" and task.read_bytes() == original
        collision.unlink()
        temp.unlink()
        for count in (0, 1, 2, 3, 12):
            task.write_bytes(original)
            request()
            command("return-to-work", "--round", "1", "--note", "Show the menus")
            args, labels = [], []
            for i in range(count):
                index = 1 if count == 1 else i % 2
                label = captions[index] if count < 3 else f"{i + 1} " + "Подпись" * 20
                (root / f"{i}.png").write_bytes(frames[index])
                args.extend(["--screenshot", f"{i}.png", "--caption", label])
                labels.append(label)
            request(*args)
            for i in range(count):
                (root / f"{i}.png").unlink()
            data = review(2)
            screenshots = data.get("screenshots", [])
            assert [s["caption"] for s in screenshots] == labels and len(data["files"]) == count + 2
            for shot in screenshots:
                path = root / shot["path"]
                assert hashlib.sha256(path.read_bytes()).hexdigest() == data["files"][shot["path"]]
            if count == 2:
                path = root / screenshots[0]["path"]
                path.write_bytes(frames[1])
                command("approve", "--round", "2", ok=False)
                native("--gallery-error")
                path.unlink()
                command("approve", "--round", "2", ok=False)
                native("--gallery-error")
                path.write_bytes(frames[0])
            native("--gallery")
            if count == 2:
                native("--gallery-history")
            elif count == 1:
                command("approve", "--round", "2")
                assert review(2)["state"] == "accepted"
            for shot in screenshots:
                (root / shot["path"]).unlink()
        print("PASS ordered copies, PNG validation, approval guard, 0/1/2/3/12 and history")


if __name__ == "__main__":
    run(*(Path(arg).resolve() for arg in sys.argv[1:]))
