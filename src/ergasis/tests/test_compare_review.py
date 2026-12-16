"""Small deterministic tests for the Penpot/Qt review gate."""
import unittest

from compare_review import AA_COLOR, compare_review, contour_diagnostic, layer_maps, peak_window


BG = bytes((20, 20, 20, 255))
INK = bytes((240, 240, 240, 255))


def frame(edge=80, shift=0, ink=INK, size=32, **attributes):
    label = dict(x=2, y=2, width=10, height=12, text="I", family="Golos Text",
                 size=12, weight=500)
    label.update(attributes)
    rgba = bytearray(BG * size * size)
    for y in range(3, 13):
        p = (y * size + 5 + shift) * 4
        shade = bytes((edge, edge, edge, 255))
        rgba[p:p+16] = shade + ink * 2 + shade
    return dict(width=size, height=size, labels=[label]), bytes(rgba)


class ReviewTest(unittest.TestCase):
    def test_coverage_only_keeps_full_denominator(self):
        metrics, diff = compare_review(frame(), frame(100), frame(100))
        self.assertEqual(metrics["pixels"], 1024)
        self.assertEqual(metrics["raw_diff"], 20)
        self.assertEqual(metrics["estimated_aa"], 20)
        self.assertEqual(metrics["adjusted_percent"], 100)
        self.assertTrue(metrics["passed"])
        self.assertEqual(diff.count(bytes.fromhex("00e5ffff")), 20)

    def test_no_discount_for_ambiguous_changes(self):
        for candidate in (frame(100, shift=1), frame(100, x=3), frame(100, text="7"),
                          frame(100, family="JetBrains Mono"), frame(100, weight=600),
                          frame(100, ink=bytes((240, 200, 200, 255))), frame(170), frame(20)):
            with self.subTest(label=candidate[0]["labels"]):
                metrics, _ = compare_review(frame(), candidate, candidate)
                self.assertEqual(metrics["estimated_aa"], 0)
                self.assertFalse(metrics["passed"])

    def test_native_guard_catches_one_pixel_even_on_an_edge(self):
        info, pixels = frame()
        for x in (5, 6, 10, 20):
            changed = bytearray(pixels)
            start = (32 * 5 + x) * 4
            changed[start:start+4] = bytes((81, 81, 81, 255))
            metrics, _ = compare_review(frame(), (info, bytes(changed)), frame())
            self.assertEqual(metrics["estimated_aa"], 0)
            self.assertTrue(metrics["meets_target"])
            self.assertEqual(metrics["native_changed_pixels"], 1)
            self.assertFalse(metrics["passed"])

    def test_percentage_boundary(self):
        info, pixels = frame(size=100)
        for count in (100, 101):
            candidate = info, pixels[:-4*count] + INK * count
            metrics, _ = compare_review((info, pixels), candidate, candidate)
            self.assertEqual(metrics["passed"], count == 100)

    def test_text_control_cannot_discount_an_icon_inside_the_label_box(self):
        design, actual = frame(), frame(100)
        background = bytearray(BG * 1024)
        # Leave one putative edge in the background, as if it belonged to an icon.
        p = 4 * (32 * 5 + 5)
        background[p:p+4] = actual[1][p:p+4]
        metrics, diff = compare_review(design, actual, actual, background)
        counts, maps = layer_maps(design[1], actual[1], background, diff)
        self.assertEqual(counts, {"qt_ink": 19, "outside_qt_ink": 1})
        self.assertEqual(metrics["estimated_aa"], 19)
        self.assertEqual(metrics["residual"], 1)
        self.assertEqual(maps["aa"].count(AA_COLOR), 19)
        self.assertNotEqual(maps["outside"][p], 0)

    def test_small_intensity_error_does_not_override_target(self):
        reference = frame()
        info, pixels = reference
        changed = info, pixels.replace(BG, bytes((21, 20, 20, 255)))
        metrics, _ = compare_review(reference, changed, changed, BG * 1024)
        self.assertGreater(metrics["intensity_percent"], 99)
        self.assertLess(metrics["adjusted_percent"], 99)
        self.assertFalse(metrics["passed"])

    def test_changed_metadata_without_image_change(self):
        for candidate in (frame(text="1"), frame(x=3), frame(weight=600)):
            metrics, _ = compare_review(frame(), candidate, frame())
            self.assertEqual(metrics["raw_diff"], 0)
            self.assertFalse(metrics["passed"])

    def test_typography_must_also_match_penpot(self):
        reference = frame(color="#f0f0f0")
        for change in ({"size": 11}, {"weight": 600}, {"color": "#f0f0ef"},
                       {"family": "Fallback"}, {"text": "1"}):
            candidate = frame(color="#f0f0f0")
            candidate[0]["labels"][0].update(change)
            metrics, _ = compare_review(reference, candidate, candidate)
            self.assertTrue(metrics["meets_target"])
            self.assertFalse(metrics["typography_equal"])
            self.assertFalse(metrics["passed"])

    def test_icon_guard_is_independent_of_global_percentage(self):
        reference = frame(size=100)
        reference[0]["icons"] = [["mark", 0, 0, 16, 16]]
        self.assertTrue(compare_review(reference, reference, reference)[0]["passed"])
        for candidate in (frame(size=100, shift=1), (reference[0], BG * 10000)):
            metrics, _ = compare_review(reference, candidate, candidate)
            self.assertTrue(metrics["meets_target"])
            self.assertEqual(metrics["icon_failures"][0]["name"], "mark")
            self.assertFalse(metrics["passed"])

    def test_peak_can_cross_tile_boundaries_and_touch_bottom_right(self):
        mask = bytearray(31 * 29)
        for y in range(13, 29):
            mask[31*y+15:31*y+31] = bytes([1]) * 16
        self.assertEqual(peak_window(mask, 31, 29), dict(x=15, y=13, size=16, count=256))

    def test_contours_are_diagnostic_and_require_an_unchanged_native_frame(self):
        ref = frame(color="#f0f0f0")
        qt = frame(100, color="#f0f0f0")
        background = BG * 1024
        metrics, _ = compare_review(ref, qt, qt, background)
        overlay = contour_diagnostic(ref[0], ref[1], qt[1], background, metrics)
        self.assertEqual(overlay.count(AA_COLOR), 20)
        self.assertEqual(metrics["contours"]["percent"], 100)
        changed, _ = compare_review(ref, qt, ref, background)
        self.assertIsNone(contour_diagnostic(ref[0], ref[1], qt[1], background, changed))
        self.assertFalse(changed["passed"])

    def test_contour_crossing_stays_in_diff(self):
        ref = frame(color="#f0f0f0")
        qt = frame(170, color="#f0f0f0")
        metrics, _ = compare_review(ref, qt, qt, BG * 1024)
        contour_diagnostic(ref[0], ref[1], qt[1], BG * 1024, metrics)
        self.assertEqual(metrics["contours"]["residual"], 20)
        self.assertFalse(metrics["passed"])

    def test_resize_fails(self):
        with self.assertRaises(ValueError):
            compare_review(frame(), frame(size=33), frame())


if __name__ == "__main__":
    unittest.main()
