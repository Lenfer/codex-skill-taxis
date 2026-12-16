"""Compare a Penpot export and Qt capture with their same-stem label JSON.

Use an independent, locked native capture from the same environment as the
third input. It guards against small regressions even inside estimated AA.
"""
import argparse
from collections import Counter
from itertools import combinations
import json
from math import ceil, floor
from pathlib import Path
import re

from compare_pixels import read_png, write_png


TARGET = 99
AA_COLOR = bytes.fromhex("00e5ffff")


def capture(path):
    width, height, rgba = read_png(path)
    info = json.loads(path.with_suffix(".json").read_text(encoding="utf-8"))
    if (width, height) != (info["width"], info["height"]) or not info["labels"]:
        raise ValueError(f"Missing labels or size mismatch for {path}")
    return info, rgba


def matching_boxes(design, native):
    """Only unambiguous runs of identical type at the same origin."""
    fields = ("text", "family", "size", "weight")
    width, height = design["width"], design["height"]
    for label in design["labels"]:
        matches = [other for other in native["labels"]
                   if all(label[k] == other[k] for k in fields)
                   and ("color" not in label or label["color"] == other.get("color"))
                   and all(abs(label[k] - other[k]) <= 0.5 for k in ("x", "y"))]
        if len(matches) != 1 or not label["text"].strip():
            continue
        runs = label, matches[0]
        left = max(0, ceil(max(r["x"] for r in runs)))
        top = max(0, ceil(max(r["y"] for r in runs)))
        right = min(width, floor(min(r["x"] + r["width"] for r in runs)))
        bottom = min(height, floor(min(r["y"] + r["height"] for r in runs)))
        if right - left >= 3 and bottom - top >= 3:
            yield left, top, right, bottom


def palette(pixels):
    counts = Counter(pixels)
    background = max(counts, key=counts.get)
    foreground = max(counts, key=lambda c: sum((a-b)**2 for a, b in zip(c, background)))
    return background, foreground


def coverage(color, background, foreground, channel):
    # Require an opaque mixture on the exact same RGB ramp, allowing only
    # integer rounding in the other channels. Never discount a solid pixel.
    if color[3] != 255:
        return None
    t = (color[channel] - background[channel]) / (foreground[channel] - background[channel])
    if 0 < t < 1 and all(abs(c - (b + t * (f - b))) <= 1
                         for c, b, f in zip(color, background, foreground)):
        return t
    return None


def edges(ref, img, stride, box):
    left, top, right, bottom = box
    width = right - left
    offsets = [4 * (y * stride + x) for y in range(top, bottom) for x in range(left, right)]
    a, b = ([data[p:p+4] for p in offsets] for data in (ref, img))
    if a == b:
        return
    bg, fg = palette(a)
    if bg == fg or (bg, fg) != palette(b) or bg[3] != 255 or fg[3] != 255:
        return
    channel = max(range(3), key=lambda i: abs(fg[i] - bg[i]))
    if abs(fg[channel] - bg[channel]) < 32:
        return

    # A one-pixel translation fitting better than zero disqualifies the run.
    # Never translate the screenshots to improve the score.
    inner = [i for i in range(width, len(a) - width) if 0 < i % width < width - 1]
    neighbors = [dy * width + dx for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dx or dy]

    def distance(shift):
        return sum(abs(a[i][channel] - b[i + shift][channel]) for i in inner)

    direct = distance(0)
    if any(distance(shift) < direct for shift in neighbors):
        return
    for i in inner:
        if a[i] == b[i]:
            continue
        u, v = (coverage(c, bg, fg, channel) for c in (a[i], b[i]))
        if u is None or v is None or (u >= 0.5) != (v >= 0.5):
            continue
        # Both a solid stroke and empty background must be anchored at the
        # same coordinates in the two 3x3 neighborhoods.
        fixed = {a[i+d] for d in neighbors if a[i+d] == b[i+d]}
        if bg in fixed and fg in fixed:
            yield offsets[i]


def text_inventory(info, with_color):
    # Penpot can split a wrapped title across layers, while Qt can split a
    # counter into an editable value and a suffix. Keep punctuation and counts.
    fields = ["family", "size", "weight"] + (["color"] if with_color else [])
    return Counter((token, *(label.get(field) for field in fields))
                   for label in info["labels"] if 0 <= label["y"] < info["height"]
                   for token in re.findall(r"\w+|[^\w\s]", label["text"]))


def peak_window(mask, width, height):
    """Densest square at every possible origin, using one rolling row."""
    size = min(16, width, height)
    columns = [0] * width
    best = dict(x=0, y=0, size=size, count=0)
    for y in range(height):
        count = 0
        for x in range(width):
            index = y * width + x
            columns[x] += mask[index]
            if y >= size:
                columns[x] -= mask[index - size * width]
            count += columns[x]
            if x >= size:
                count -= columns[x - size]
            if x >= size - 1 and y >= size - 1 and count > best["count"]:
                best.update(x=x-size+1, y=y-size+1, count=count)
    return best


def icon_failures(design, ref, img):
    """Compare each reference icon with its background and nearby translations.

    Offsets are diagnostic only. Never register the images before scoring.
    """
    width, height = design["width"], design["height"]
    failures = []
    for name, x, y, w, h in design.get("icons", []):
        if not (0 <= x < x+w <= width and 0 <= y < y+h <= height):
            raise ValueError(f"Invalid icon bounds for {name}")
        offsets = [4 * (j * width + i) for j in range(y, y+h) for i in range(x, x+w)]
        bg = Counter(ref[p:p+4] for p in offsets).most_common(1)[0][0]
        contrast = sum(max(abs(a-b) for a, b in zip(ref[p:p+4], bg)) for p in offsets)

        def distance(dx, dy):
            shift = 4 * (dy * width + dx)
            return sum(max(abs(ref[p+c] - img[p+shift+c]) for c in range(4)) for p in offsets)

        direct = distance(0, 0)
        if not contrast or 2 * direct >= contrast:
            failures.append(dict(name=name, x=x, y=y, reason="missing or wrong appearance"))
        elif direct and any(distance(dx, dy) < direct
                            for dx in (-1, 0, 1) for dy in (-1, 0, 1)
                            if (dx or dy) and 0 <= x+dx <= width-w and 0 <= y+dy <= height-h):
            failures.append(dict(name=name, x=x, y=y, reason="shift"))
    return failures


def ink_side(pixel, background, ink):
    """Project RGB onto the background-to-ink segment and bisect at 50% coverage."""
    if pixel[3] != 255 or background[3] != 255:
        return None
    axis = [a-b for a, b in zip(ink[:3], background)]
    delta = [a-b for a, b in zip(pixel[:3], background)]
    length = sum(v*v for v in axis)
    if not length:
        return None
    t = sum(a*b for a, b in zip(axis, delta)) / length
    # Allow for rounding of the two colour endpoints and the blended pixel.
    if not 0 <= t <= 1 or any(abs(a - t*b) > 1.5 for a, b in zip(delta, axis)):
        return None
    return t >= 0.5


def contour_diagnostic(design, ref, img, background, result):
    """Secondary view only. Changes of tone on the same side of a contour
    do not prove antialiasing and never relax the strict acceptance test.
    """
    if (result["native_changed_pixels"] or not result["native_metadata_equal"]
            or not result["typography_equal"] or not result["colors_checked"]
            or result["icon_failures"]):
        return None
    width, height = design["width"], design["height"]
    same = {}

    def offsets(x, y, w, h):
        for row in range(max(0, y), min(height, y+h)):
            for col in range(max(0, x), min(width, x+w)):
                p = 4 * (row * width + col)
                yield p

    def classify(p, bg, fg, kind):
        a, b = ref[p:p+4], img[p:p+4]
        if a == b:
            return
        side = ink_side(a, bg, fg)
        if side is not None and side == ink_side(b, bg, fg):
            same[p] = kind

    for label in design["labels"]:
        if not 0 <= label["y"] < height:
            continue
        fg = bytes.fromhex(label["color"].lstrip("#"))
        for p in offsets(*(round(label[k]) for k in ("x", "y", "width", "height"))):
            classify(p, background[p:p+4], fg, "text")
    for _, x, y, w, h in design.get("icons", []):
        points = list(offsets(x, y, w, h))
        bg, fg = palette(ref[p:p+4] for p in points)
        # Multicolour artwork has no single ink ramp.
        if any(ink_side(ref[p:p+4], bg, fg) is None for p in points):
            continue
        for p in points:
            classify(p, bg, fg, "icon")

    residual = result["raw_diff"] - len(same)
    result["contours"] = dict(same_side=Counter(same.values()), residual=residual,
                              percent=round(100 * (1 - residual / result["pixels"]), 4))
    overlay = bytearray(ref.translate(bytes(c // 3 for c in range(256))))
    overlay[3::4] = b"\xff" * result["pixels"]
    colors = {"text": AA_COLOR, "icon": bytes.fromhex("ffb440ff")}
    for p in range(0, len(ref), 4):
        if ref[p:p+4] != img[p:p+4]:
            overlay[p:p+4] = colors.get(same.get(p), b"\xff\x35\x60\xff")
    return overlay


def compare_review(reference, actual, baseline, background=None):
    design, ref = reference
    native, img = actual
    previous, locked = baseline
    width, height = design["width"], design["height"]
    total = width * height
    for info, data in (reference, actual, baseline):
        if (info["width"], info["height"]) != (width, height) or len(data) != total * 4:
            raise ValueError("Captures must have identical dimensions at 1x")

    if background is not None and len(background) != len(img):
        raise ValueError("Incorrect background size")
    boxes = list(matching_boxes(design, native))
    # A new native pixel can never earn an AA exemption, even on a text edge.
    estimated = {p for box in boxes for p in edges(ref, img, width, box)
                 if img[p:p+4] == locked[p:p+4]
                 and (background is None or img[p:p+4] != background[p:p+4])}
    diff = bytearray(ref.translate(bytes(c // 3 for c in range(256))))
    diff[3::4] = b"\xff" * total
    strong = bytearray(total)
    raw = changed = total_delta = 0
    for p in range(0, len(ref), 4):
        pixel = img[p:p+4]
        changed += pixel != locked[p:p+4]
        if pixel != ref[p:p+4]:
            raw += 1
            delta = max(abs(x - y) for x, y in zip(pixel, ref[p:p+4]))
            total_delta += delta
            # Localise high-contrast residuals without relaxing the 99% gate.
            strong[p // 4] = delta >= 32 and p not in estimated
            diff[p:p+4] = AA_COLOR if p in estimated else b"\xff\x35\x60\xff"
    residual = raw - len(estimated)
    meets_target = 100 * (total - residual) >= TARGET * total
    use_colors = all("color" in l for l in design["labels"] if 0 <= l["y"] < height)
    text_equal = text_inventory(design, use_colors) == text_inventory(native, use_colors)
    failures = icon_failures(design, ref, img)
    result = dict(width=width, height=height, pixels=total, raw_diff=raw,
                  raw_percent=round(100 * (total - raw) / total, 4),
                  intensity_percent=round(100 * (1 - total_delta / (255 * total)), 4),
                  matched_runs=len(boxes), estimated_aa=len(estimated), residual=residual,
                  adjusted_percent=round(100 * (total - residual) / total, 4),
                  target_percent=TARGET, meets_target=meets_target,
                  native_changed_pixels=changed, native_metadata_equal=native == previous,
                  typography_equal=text_equal, colors_checked=use_colors,
                  icons_checked=len(design.get("icons", [])), icon_failures=failures,
                  peak_delta_ge_32=peak_window(strong, width, height),
                  passed=meets_target and changed == 0 and native == previous
                  and text_equal and not failures)
    return result, diff


def layer_maps(ref, img, background, diff):
    """Show actual text ink separately from likely AA. No change to the gate."""
    ink = bytearray(len(img))
    ink[3::4] = b"\xff" * (len(img) // 4)
    other = ink.copy()
    magnitude = ink.copy()
    aa_only = ink.copy()
    counts = Counter()
    for p in range(0, len(img), 4):
        a, b = ref[p:p+4], img[p:p+4]
        if a == b:
            continue
        delta = max(abs(x - y) for x, y in zip(a, b))
        # The square root makes small residuals visible. Scores use linear deltas.
        strength = round((255 * delta) ** 0.5)
        if b != background[p:p+4]:
            aa = diff[p:p+4] == AA_COLOR
            if aa:
                aa_only[p:p+4] = AA_COLOR
            ink[p:p+4] = AA_COLOR if aa else b"\xff\xb4\x40\xff"
            color = (0, strength, strength)
            counts["qt_ink"] += 1
        else:
            color = (strength, strength // 4, strength // 2)
            other[p:p+3] = bytes(color)
            counts["outside_qt_ink"] += 1
        magnitude[p:p+3] = bytes(color)
    return counts, {"ink": ink, "outside": other, "magnitude": magnitude, "aa": aa_only}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("penpot", type=Path)
    parser.add_argument("qt", type=Path)
    parser.add_argument("diff", type=Path)
    parser.add_argument("--baseline", type=Path, required=True, help="Pinned Qt PNG with JSON")
    parser.add_argument("--background", type=Path, help="Qt control with text ink set to transparent")
    args = parser.parse_args()
    inputs = [args.penpot, args.qt, args.baseline]
    if any(a.samefile(b) for a, b in combinations(inputs, 2)):
        parser.error("Use separate design, candidate and pinned Qt captures")
    if args.background:
        inputs.append(args.background)
    if args.diff.suffix.lower() != ".png":
        parser.error("A PNG output path is required")
    outputs = {args.diff: None}
    try:
        reference, actual, baseline = map(capture, (args.penpot, args.qt, args.baseline))
        background = None
        if args.background:
            width, height, background = read_png(args.background)
            if (width, height) != (actual[0]["width"], actual[0]["height"]):
                parser.error("Background dimensions differ from Qt capture")
        result, diff = compare_review(reference, actual, baseline, background)
        if background is not None:
            counts, maps = layer_maps(reference[1], actual[1], background, diff)
            contours = contour_diagnostic(reference[0], reference[1], actual[1], background, result)
            if contours is not None:
                maps["contours"] = contours
            result["layers"] = counts
            for name, data in maps.items():
                path = args.diff.with_name(f"{args.diff.stem}-{name}.png")
                outputs[path] = data
    except ValueError as exc:
        parser.error(str(exc))
    outputs[args.diff] = diff
    for path in outputs:
        if path.exists() and any(path.samefile(p) for p in inputs):
            parser.error("A diff output would overwrite an input")
    for path, data in outputs.items():
        write_png(path, result["width"], result["height"], data)
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if result["passed"] else 1)
