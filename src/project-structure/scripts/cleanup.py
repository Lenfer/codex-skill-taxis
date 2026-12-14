#!/usr/bin/env python3
"""Inventory temporary files and explain cleanup proposals. Never remove files."""

import argparse
import json
import math
import os
import re
import stat
import subprocess
import sys
import time
from collections import Counter, defaultdict, deque
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import unquote, urlsplit
from uuid import uuid4


ROOT_BUCKETS = {"_outputs", "_reports", "_research", "_work", "_tmp", "_temp"}
SOURCE_BUCKETS = {"_dist", "_tmp", "_temp"}
DEPENDENCY_DIRS = {"node_modules", "__pycache__", "vendor"}
TEMP_SUFFIXES = {".tmp", ".temp", ".swp", ".swo", ".bak", ".orig"}
HISTORY = Path("_reports/taxis-cleanup")
TEXT_LIMIT = 2 * 1024 * 1024
MARKDOWN_LINK = re.compile(r"\]\(\s*(<[^>\n]+>|[^\s)]+)")
TOKEN_CHAR = r"""[^\s'"<>`|,;=()\[\]{}]"""
PATH_TOKEN = re.compile(rf"(?<!{TOKEN_CHAR}){TOKEN_CHAR}*/{TOKEN_CHAR}*")
QUOTED_PATH = re.compile(r"""(["'`])([^\r\n]+?)\1""")


def git(root, *args, data=None, allowed=(0,)):
    result = subprocess.run(
        ["git", "--no-optional-locks", "-C", str(root), *args],
        input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )
    if result.returncode not in allowed:
        raise ValueError(result.stderr.decode(errors="replace").strip() or "Git inventory failed")
    return result.stdout


def paths_from_git(data):
    return {Path(os.fsdecode(name)) for name in data.split(b"\0") if name}


def walk_error(error):
    raise error


def inventory(root, visible, extra_buckets, known_parents):
    candidates = {}
    project_files = []
    for current, dirs, files in os.walk(root, onerror=walk_error):
        directory = Path(current).relative_to(root)
        symlinks = {name for name in dirs if (root / directory / name).is_symlink()}
        dirs[:] = sorted(set(dirs) - symlinks - {".git"})
        in_source = bool(directory.parts) and directory.parts[0] == "src"
        for name in list(dirs):
            path = directory / name
            if path == HISTORY:
                dirs.remove(name)
            elif path in extra_buckets or (directory == Path(".") and name in ROOT_BUCKETS) or (
                in_source and name in SOURCE_BUCKETS
            ):
                dirs.remove(name)
                for child in sorted((root / path).iterdir()):
                    relative = child.relative_to(root)
                    if relative != HISTORY:
                        candidates[relative] = None
            elif path not in known_parents and not (
                (in_source or path == Path("src"))
                and not name.startswith(".") and name not in DEPENDENCY_DIRS
            ):
                # Untracked dependency trees are not part of project reference scanning.
                dirs.remove(name)
        for name in sorted(set(files) | symlinks):
            path = directory / name
            if path in extra_buckets or (
                directory == Path(".") and name in ROOT_BUCKETS
            ) or (in_source and name in SOURCE_BUCKETS) or (
                path.suffix.lower() in TEMP_SUFFIXES or name.endswith("~")
            ):
                candidates[path] = None
            elif path in visible:
                project_files.append(path)
    return candidates, project_files


def file_tree(root, path):
    yield path
    if (root / path).is_symlink() or not (root / path).is_dir():
        return
    for current, dirs, files in os.walk(root / path, onerror=walk_error):
        directory = Path(current).relative_to(root)
        for name in sorted(set(dirs) | set(files)):
            yield directory / name
        dirs[:] = sorted(
            name for name in dirs if name != ".git" and not (root / directory / name).is_symlink()
        )


def references(value):
    for match in MARKDOWN_LINK.finditer(value):
        yield match.group(1).strip("<>"), True
    for match in PATH_TOKEN.finditer(value):
        yield match.group().rstrip(".!?"), False
    for match in QUOTED_PATH.finditer(value):
        token = match.group(2)
        if "/" in token and " " in token:
            yield token, False


def resolve_reference(token, source, roots):
    if token.startswith("file://"):
        url = urlsplit(token)
        if url.netloc not in ("", "localhost"):
            return
        token = url.path
    elif "://" in token:
        return
    token = unquote(re.split(r"#|:(?=\d)", token, maxsplit=1)[0])
    if not token:
        return
    if token.startswith("~/"):
        token = os.path.expanduser(token)
    path = Path(os.path.normpath(token))
    if path.is_absolute():
        for root in roots:
            if path.is_relative_to(root):
                yield path.relative_to(root)
        return
    yield Path(os.path.normpath(source / token))
    if source != Path(".") and not token.startswith(("../", "./")):
        yield path


def owners(path, candidates, descendants=None):
    if not path.parts or path.parts[0] == "..":
        return
    for ancestor in (path, *path.parents):
        if ancestor in candidates:
            yield ancestor
            return
    if descendants and path != Path("."):
        yield from descendants.get(str(path), ())


def file_references(root, path, info, scan_skips):
    if stat.S_ISLNK(info.st_mode):
        yield os.readlink(root / path), True
    elif stat.S_ISREG(info.st_mode):
        with (root / path).open("rb") as handle:
            prefix = handle.read(8192)
            if b"\0" in prefix:
                scan_skips["binary"] += 1
                return
            if info.st_size > TEXT_LIMIT:
                scan_skips["large_text"] += 1
                return
            data = prefix + handle.read(TEXT_LIMIT - len(prefix))
        try:
            content = data.decode("utf-8")
        except UnicodeError:
            scan_skips["non_utf8"] += 1
            return
        yield from references(content)


def add_references(items, source, roots, candidates, descendants, result, prefix, own=None):
    relative_base = f"{source}/" if source != Path(".") else ""
    for token, explicit in items:
        if not explicit and not token.startswith(("/", "~", "file:", ".")) and ".." not in token:
            first = unquote(token).split("/", 1)[0]
            if first not in descendants and relative_base + first not in descendants:
                continue
        for resolved in resolve_reference(token, source, roots):
            for owner in owners(resolved, candidates, descendants if explicit else None):
                if owner != own:
                    result[owner].add(prefix)


def read_chat_evidence(path):
    if path is None:
        return {"coverage": "unchecked", "notes": [], "references": []}
    evidence = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(evidence, dict) or evidence.get("coverage") not in ("partial", "checked"):
        raise ValueError("Chat evidence requires coverage 'partial' or 'checked'.")
    if not isinstance(evidence.get("notes"), list) or not evidence["notes"] or not all(
        isinstance(note, str) and note.strip() for note in evidence["notes"]
    ):
        raise ValueError("Chat evidence requires notes describing the sources checked and any gaps.")
    if not isinstance(evidence.get("references"), list) or not all(
        isinstance(ref, dict) and all(
            isinstance(ref.get(key), str) and ref[key].strip() for key in ("path", "chat_id")
        ) for ref in evidence["references"]
    ):
        raise ValueError("Chat evidence requires references with path and chat_id.")
    return evidence


def audit(root, aliases, extra_buckets, days, evidence):
    now = time.time()
    tracked = paths_from_git(git(root, "ls-files", "-z", "--cached"))
    untracked = paths_from_git(git(root, "ls-files", "-z", "--others", "--exclude-standard"))
    visible = tracked | untracked
    known_parents = {parent for path in visible for parent in path.parents}
    known_parents.update(parent for path in extra_buckets for parent in path.parents)
    candidates, project_files = inventory(root, visible, extra_buckets, known_parents)
    descendants = defaultdict(list)
    for path in candidates:
        for part in (path, *path.parents):
            descendants[str(part)].append(path)
    sample_paths = [
        str(path) + ("/" if (root / path).is_dir() and not (root / path).is_symlink() else "")
        for path in candidates
    ]
    ignored = paths_from_git(git(
        root, "check-ignore", "--no-index", "-z", "--stdin",
        data=b"".join(os.fsencode(path) + b"\0" for path in sample_paths), allowed=(0, 1),
    ))

    roots = [root, *aliases]
    reasons = defaultdict(set)
    links = defaultdict(lambda: defaultdict(set))
    project_skips = Counter()
    temporary_skips = Counter()
    gaps = []
    if not candidates:
        project_files = []
    for path in project_files:
        try:
            info = (root / path).lstat()
            add_references(
                file_references(root, path, info, project_skips), path.parent, roots, candidates,
                descendants, reasons,
                ("project_reference", str(path)),
            )
        except FileNotFoundError:
            # Git still lists tracked files deleted in the working tree.
            if path in untracked:
                gaps.append(str(path))
        except OSError:
            gaps.append(str(path))

    for path in visible:
        for owner in owners(path, candidates):
            original = "tracked_by_git" if path in tracked else "visible_to_git"
            reasons[owner].add((original, str(path)))

    for path in candidates:
        latest = 0.0
        size = 0
        member_count = 0
        if path not in ignored:
            reasons[path].add(("visible_to_git", str(path)))
        try:
            for member in file_tree(root, path):
                info = (root / member).lstat()
                member_count += 1
                if member.name == ".git":
                    reasons[path].add(("nested_git", str(member)))
                    continue
                latest = max(latest, info.st_mtime)
                if stat.S_ISREG(info.st_mode):
                    size += info.st_size
                if not (stat.S_ISREG(info.st_mode) or stat.S_ISDIR(info.st_mode)):
                    reasons[path].add(("special_file", str(member)))
                add_references(
                    file_references(root, member, info, temporary_skips), member.parent, roots, candidates,
                    descendants, links[path], ("temporary_reference", str(member)), own=path,
                )
        except OSError as error:
            reasons[path].add(("scan_error", str(error.filename or path)))
            gaps.append(str(path))
        age_days = (now - latest) / 86400 if member_count else None
        if age_days is not None and age_days < days:
            reasons[path].add(("recent", str(path)))
        candidates[path] = {
            "path": str(path), "bytes": size, "entries": member_count,
            "latest_mtime": datetime.fromtimestamp(latest, timezone.utc).isoformat()
            if latest else None,
            "age_days": round(age_days, 2) if age_days is not None else None,
        }

    for ref in evidence["references"]:
        add_references(
            [(ref["path"], True)], Path("."), roots, candidates, descendants, reasons,
            ("chat_reference", ref["chat_id"]),
        )

    pending = deque(path for path in candidates if reasons[path])
    protected = set(pending)
    while pending:
        source = pending.popleft()
        for target, sources in links[source].items():
            reasons[target].update(sources)
            if target not in protected:
                protected.add(target)
                pending.append(target)

    counts = Counter()
    sizes = Counter()
    results = []
    for path, entry in candidates.items():
        kinds = {kind for kind, _ in reasons[path]}
        if kinds - {"recent", "scan_error"}:
            status = "keep"
        elif "recent" in kinds:
            status = "recent"
        elif evidence["coverage"] != "checked" or gaps or kinds:
            status = "review"
        else:
            status = "propose"
        entry["status"] = status
        entry["evidence"] = [
            {"kind": kind, "source": source} for kind, source in sorted(reasons[path])
        ]
        entry["temporary_dependencies"] = sorted(str(target) for target in links[path])
        counts[status] += 1
        sizes[status] += entry["bytes"]
        results.append(entry)

    return {
        "schema_version": 1,
        "scanned_at": datetime.fromtimestamp(now, timezone.utc).isoformat(),
        "root": str(root),
        "reference_roots": [str(alias) for alias in aliases],
        "age_threshold_days": days,
        "chat_check": {"coverage": evidence["coverage"], "notes": evidence["notes"]},
        "scan_errors": sorted(set(gaps)),
        "content_skipped": {"project": dict(project_skips), "temporary": dict(temporary_skips)},
        "summary": dict(counts),
        "bytes_by_status": dict(sizes),
        "entries": sorted(results, key=lambda entry: entry["path"]),
    }


def save_report(root, payload):
    directory = root / HISTORY
    for part in (directory.parent, directory):
        if part.is_symlink():
            raise ValueError(f"Report directory is a symlink: {part}")
    directory.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    path = directory / f"{stamp}-{uuid4().hex[:8]}.json"
    pending = path.with_suffix(".tmp")
    with pending.open("x", encoding="utf-8") as handle:
        handle.write(payload)
    pending.rename(path)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    parser.add_argument("--days", type=float, default=14)
    parser.add_argument("--chat-evidence", type=Path)
    parser.add_argument("--reference-root", action="append", default=[], type=Path)
    parser.add_argument("--extra-bucket", action="append", default=[], type=Path)
    parser.add_argument("--record", action="store_true", help="Save a dated report under _reports.")
    args = parser.parse_args()
    try:
        root = args.project.resolve(strict=True)
        git_root = Path(os.fsdecode(git(root, "rev-parse", "--show-toplevel").rstrip(b"\n"))).resolve()
        if root != git_root:
            raise ValueError("Use the Git project root.")
        if not math.isfinite(args.days) or args.days <= 0:
            raise ValueError("--days must be positive and finite.")
        if any(
            path.is_absolute() or not path.parts or ".." in path.parts or
            any(part.startswith(".") for part in path.parts) or
            path.is_relative_to(HISTORY) or HISTORY.is_relative_to(path)
            for path in args.extra_bucket
        ):
            raise ValueError("--extra-bucket must be a local project path outside the report history.")
        aliases = [path.resolve() for path in args.reference_root]
        evidence = read_chat_evidence(args.chat_evidence)
        report = audit(root, aliases, set(args.extra_bucket), args.days, evidence)
        payload = json.dumps(report, ensure_ascii=True, indent=2) + "\n"
        if args.record:
            print(f"Report saved to {save_report(root, payload)}", file=sys.stderr)
        print(payload, end="")
    except (OSError, ValueError) as error:
        parser.exit(2, f"cleanup: {error}\n")


if __name__ == "__main__":
    main()
