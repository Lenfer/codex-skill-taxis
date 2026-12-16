"""Compare two lossless screenshots at their original size."""
import argparse
import json
from pathlib import Path
import subprocess


def read_png(path):
    size = subprocess.check_output(
        ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
         "stream=width,height", "-of", "csv=s=x:p=0", str(path)],
        text=True,
    ).strip()
    width, height = map(int, size.split("x"))
    data = subprocess.check_output(
        ["ffmpeg", "-v", "error", "-i", str(path), "-frames:v", "1",
         "-f", "rawvideo", "-pix_fmt", "rgba", "-"],
    )
    if len(data) != width * height * 4:
        raise RuntimeError(f"Unexpected decoded image size for {path}")
    return width, height, data


def write_png(output, width, height, rgba):
    subprocess.run(
        ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pixel_format", "rgba",
         "-video_size", f"{width}x{height}", "-i", "-", "-frames:v", "1", str(output)],
        input=rgba, check=True,
    )


def compare(reference, actual, output):
    rw, rh, ref = read_png(reference)
    aw, ah, img = read_png(actual)
    width, height = max(rw, aw), max(rh, ah)
    diff = bytearray()
    exact = within_eight = error = compared = 0
    for y in range(height):
        for x in range(width):
            if (x >= rw or y >= rh) and (x >= aw or y >= ah):
                diff.extend((16, 16, 16, 255))
                continue
            compared += 1
            if x >= rw or y >= rh or x >= aw or y >= ah:
                diff.extend((255, 186, 72, 255))
                error += 255
                continue
            p = (y * rw + x) * 4
            q = (y * aw + x) * 4
            delta = max(abs(a - b) for a, b in zip(ref[p:p + 4], img[q:q + 4]))
            exact += delta == 0
            within_eight += delta <= 8
            error += delta
            if delta == 0:
                diff.extend((*[c // 2 for c in ref[p:p + 3]], 255))
            else:
                diff.extend((max(72, min(255, 64 + delta * 3)), 12, 82, 255))
    write_png(output, width, height, diff)
    return dict(reference_size=[rw, rh], actual_size=[aw, ah], compared=compared,
                exact_pixels=exact, differing_pixels=compared - exact,
                exact_percent=round(100 * exact / compared, 4),
                within_8_percent=round(100 * within_eight / compared, 4),
                mean_max_channel_delta=round(error / compared, 4))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("actual", type=Path)
    parser.add_argument("diff", type=Path)
    parser.add_argument("--min-exact", type=float, help="Required percentage of identical RGBA pixels")
    args = parser.parse_args()
    if args.min_exact is not None and not 0 <= args.min_exact <= 100:
        parser.error("--min-exact must be between 0 and 100")
    result = compare(args.reference, args.actual, args.diff)
    if args.min_exact is not None:
        result["target_percent"] = args.min_exact
        result["passed"] = result["exact_pixels"] * 100 >= args.min_exact * result["compared"]
    print(json.dumps(result, indent=2))
    if not result.get("passed", True):
        raise SystemExit(1)
