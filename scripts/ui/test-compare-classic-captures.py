#!/usr/bin/env python3
"""Deterministic output-scale checks for Classic visual comparison."""

import importlib.util
import unittest
from pathlib import Path

SCRIPT = Path(__file__).with_name("compare-classic-captures.py")
SPEC = importlib.util.spec_from_file_location("classic_compare", SCRIPT)
COMPARE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(COMPARE)


class PixelBuffer:
    def __init__(self, width, height, color):
        self.rows = [[color for _ in range(width)] for _ in range(height)]

    def __getitem__(self, point):
        x, y = point
        return self.rows[y][x]

    def __setitem__(self, point, value):
        x, y = point
        self.rows[y][x] = value


class SyntheticRgbImage:
    """Small PIL-compatible surface for dependency-free static CI checks."""

    def __init__(self, width, height, color):
        self.size = (width, height)
        self._pixels = PixelBuffer(width, height, color)

    def convert(self, mode):
        if mode != "RGB":
            raise ValueError(f"unsupported synthetic mode: {mode}")
        return self

    def load(self):
        return self._pixels


class ClassicCaptureScaleTests(unittest.TestCase):
    def test_explicit_capture_scale_normalizes_geometry(self):
        provenance = {
            "reference": {"captureScale": 1.25},
            "modern": {"captureScale": 1},
        }
        reference_scale = COMPARE.capture_scale(provenance, "reference")
        modern_scale = COMPARE.capture_scale(provenance, "modern")
        reference = COMPARE.logical_geometry(
            {"x": 90, "y": 164, "width": 1023}, reference_scale)
        modern = COMPARE.logical_geometry(
            {"x": 230, "y": 146, "width": 819}, modern_scale)
        self.assertEqual(reference, {"x": 72.0, "y": 131.2, "width": 818.4})
        self.assertEqual(modern, {"x": 230.0, "y": 146.0, "width": 819.0})
        self.assertEqual(COMPARE.geometry_delta(reference, modern)["width"], 0.6)

    def test_missing_or_invalid_capture_scale_fails_closed(self):
        for value in (None, 0, -1, float("inf"), "unknown"):
            provenance = {"reference": {}}
            if value is not None:
                provenance["reference"]["captureScale"] = value
            with self.subTest(value=value):
                with self.assertRaisesRegex(ValueError, "explicit positive number"):
                    COMPARE.capture_scale(provenance, "reference")

    def test_page_detection_rejects_narrowed_ruler_boundary(self):
        image = SyntheticRgbImage(300, 220, (238, 241, 245))
        pixels = image.load()

        # A Sidebar-narrowed ruler creates a bounded horizontal candidate.
        # Match the observed DPR2 false candidate: the ruler occupies about
        # 83.4% of the viewport and also has a light surface below its edge.
        for x in range(25, 275):
            pixels[x, 110] = (200, 200, 200)
        for x in range(25, 275):
            for y in range(111, 140):
                pixels[x, y] = (255, 255, 255)

        # The later page edge has a white surface below its bounded top edge
        # and the darker canvas remains visible outside the page.
        for x in range(60, 240):
            for y in range(151, 220):
                pixels[x, y] = (255, 255, 255)
        for x in range(60, 240):
            pixels[x, 150] = (200, 200, 200)

        self.assertEqual(COMPARE.detect_page_top(image),
                         {"x": 60, "y": 149, "width": 180})

    def test_measured_viewport_excludes_a_page_width_ruler(self):
        image = SyntheticRgbImage(300, 220, (194, 198, 201))
        pixels = image.load()
        for top, bottom in ((106, 121), (146, 220)):
            for y in range(top, bottom):
                for x in range(60, 240):
                    pixels[x, y] = (255, 255, 255)

        self.assertEqual(COMPARE.detect_page_top(image),
                         {"x": 60, "y": 105, "width": 180})
        self.assertEqual(COMPARE.detect_page_top(image, search_start_y=121),
                         {"x": 60, "y": 145, "width": 180})
        for invalid in (-1, 220, 121.5, True):
            with self.subTest(invalid=invalid):
                with self.assertRaisesRegex(ValueError, "captured pixel row"):
                    COMPARE.detect_page_top(image, search_start_y=invalid)


if __name__ == "__main__":
    unittest.main()
