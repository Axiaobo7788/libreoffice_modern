#!/usr/bin/env python3
"""Deterministic output-scale checks for Classic visual comparison."""

import importlib.util
import unittest
from pathlib import Path


SCRIPT = Path(__file__).with_name("compare-classic-captures.py")
SPEC = importlib.util.spec_from_file_location("classic_compare", SCRIPT)
COMPARE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(COMPARE)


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


if __name__ == "__main__":
    unittest.main()
