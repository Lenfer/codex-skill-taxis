"""Validate the TX-059 design against saved Penpot data. No network or writes."""

from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
from xml.etree import ElementTree as ET


HERE = Path(__file__).resolve().parent
PACKAGE = HERE.parent


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def check(value, message):
    if not value:
        raise ValueError(message)


def validate_board(screen, board, snap, texts, compare, source, masters, badges, position):
    key = screen["key"]
    path = PACKAGE / source["svg"]
    svg = ET.parse(path).getroot()
    w, h = source["viewport"]
    side = 248 if w == 1360 else 204
    tabs = svg.find("./{*}g[@id='Workspace-tabs']")
    active = "Board" if float(tabs[-2].get("width")) == 14 else "Table"
    expected = Counter(t.text for t in svg.iterfind(".//{*}text"))
    actual = Counter(texts)
    links = board["links"]
    check(board["id"] == snap["id"] == screen["id"], key + " ID")
    check(board["name"] == snap["name"], key + " name")
    check(screen["source"] == board["key"] == path.name, key + " source")
    check(board["nativeTexts"] == snap["nativeTexts"] == screen["nativeTexts"], key + " layers")
    check(screen["visibleTexts"] == len(texts), key + " visible texts")
    check(screen["size"] == [int(svg.get("width")), int(svg.get("height"))], key + " SVG size")
    check(snap["raster"] == 0, key + " raster content")
    check(snap["links"] == len(links) == board["instances"] == screen["linkedInstances"],
          key + " instance count")

    checks = {
        "sourceSHA256": source["sha256"] == digest(path) == screen["sha256"],
        "pageAndDimensions": board["xywh"] == [*position, w, h] and screen["size"] == [w, h],
        "twoTabs": len(board["top"]) == 2 and sum(t[1] == "Active" for t in board["top"]) == 1,
        "linkedLogo": masters["home"] in links and board["logo"] == [(side - 150) / 2, 6, 150, 50],
        "projectBadges": sum(item in badges for item in links) == 3,
        "linkedInstances": all(item in set(masters.values()) | badges for item in links),
        "visibleText": actual == expected and compare == {"total": len(texts), "missing": [], "extra": []},
        "drawerFocus": bool(board["focus"]) == (key == "narrow-overlay-focus"),
    }
    for i, view in enumerate(("Board", "Table")):
        state = "Active" if view == active else {"tab-focus": "Focus", "tab-hover": "Hover"}.get(key, "Rest")
        master = masters["tab" + view + state]
        tab = [view, state, side + 14 + i * 112, 0, 108, 32, master, [[23 + i, 8, 16, 16]]]
        checks[f"tab{i}"] = board["top"][i] == tab and master in links

    # Expanded, ordinary, and scrolled panels have their own inner components.
    details = svg.find("./{*}g[@id='Task-details']")
    if details is not None and key not in {"ordinary-b", "ordinary-c", "expand", "narrow-scroll"}:
        rect = [float(details[0].get(attr)) for attr in ("x", "y", "width", "height")]
        checks["drawer"] = board["drawer"] == rect and rect == [w - rect[2], 32, rect[2], h - 32]
    else:
        check(board["drawer"] is None, key + " unexpected drawer")
    if key.startswith("stress-"):
        breadcrumb = next(t.text for t in svg.iterfind(".//{*}text") if " / feature / " in (t.text or ""))
        check(snap["crumbs"] == [[breadcrumb, {1360: 192, 1024: 155, 810: 180}[w], 19]],
              key + " breadcrumb")
    check(checks == screen["checks"] and all(checks.values()), (key, checks))
    return len(checks)


def main():
    manifest = read(PACKAGE / "manifest.json")
    report = read(HERE / "penpot.json")
    kit = read(PACKAGE / "penpot-kit/penpot.json")
    components = read(HERE / "components.json")
    snapshot = read(HERE / "snapshot.json")
    compare = read(HERE / "text-checks.json")
    check(snapshot["file"] == report["file"] == kit["file"] == components["file"], "Penpot file")
    check(snapshot["rev"] == report["fileRevision"] == 338, "Penpot revision")
    check(report["tabs"] == components["tabs"] and len(report["tabs"]["meta"]) == 8, "tab masters")
    masters = {x["key"]: x["id"] for family in kit["library"] for x in family["components"]}
    masters.update({x["key"]: x["id"] for x in components["tabs"]["meta"]})
    badges = {x["componentId"] for x in kit["externalComponentRefs"] if x["name"] == "Project unread badge"}
    screens = {x["key"]: x for x in report["screens"]}
    sources = {x["name"]: x for x in manifest["screens"]}
    check(len(screens) == len(sources) == len(report["screens"]) == 42, "42 screens")
    check(set(screens) == set(sources) == {p.stem for p in (PACKAGE / "screens").glob("*.svg")}, "SVG set")
    primary = [f"{v}-{w}-{state}" for w in (1360, 1024, 810)
               for v in ("board", "table") for state in ("closed", "open")]
    states = sorted(set(screens) - set(primary))
    seen = set()
    checks = 0
    for page, keys, columns in (("primary", primary, 4), ("states", states, 5)):
        details = read(HERE / f"readback-{page}.json")
        texts = read(HERE / f"native-text-{page}.json")
        check(details["page"] == report["pages"][page]["id"] == components["pages"][page], page)
        current = next(p for p in snapshot["pages"] if p["id"] == details["page"])
        final = {b["id"]: b for b in current["boards"]}
        check(len(final) == len(details["boards"]) == len(keys) == len(texts), page + " boards")
        for i, key in enumerate(keys):
            screen, board = screens[key], details["boards"][i]
            check(screen["page"] == page and board["id"] not in seen, key + " page or duplicate")
            seen.add(board["id"])
            position = (i % columns * 1500, i // columns * 990)
            checks += validate_board(screen, board, final[board["id"]], texts[board["key"]],
                                     compare[board["key"]], sources[key], masters, badges, position)
    stats = report["stats"]
    check(checks == stats["passed"] == stats["checks"] == 431, "coverage")
    for metric, field in (("instances", "linkedInstances"), ("nativeTexts", "nativeTexts"),
                          ("visibleNativeTexts", "visibleTexts")):
        check(sum(x[field] for x in screens.values()) == stats[metric], metric)
    files = {x["file"] for x in report["exports"]}
    check(len(files) == stats["pngs"] == 10 and files == {p.name for p in HERE.glob("*.png")}, "exports")
    for item in report["exports"]:
        path = HERE / item["file"]
        source = screens[path.stem]
        header = path.read_bytes()[:24]
        check(header[:8] == b"\x89PNG\r\n\x1a\n" and digest(path) == item["sha256"], path.name)
        check(list(struct.unpack(">II", header[16:24])) == item["dimensions"] == source["size"], path.name)
        check(item["id"] == source["id"] and item["source"] == source["source"], path.name)
    for item in manifest["penpotFinal"]["artifacts"]:
        check(digest(PACKAGE / item["path"]) == item["sha256"], item["path"])
    print(f"TX-059 OK · {len(seen)} screens · {checks} checks · {stats['instances']} instances · "
          f"{stats['visibleNativeTexts']} visible texts · {len(files)} PNG exports")


if __name__ == "__main__":
    main()
