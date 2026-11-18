#!/usr/bin/env python3
"""Build a small, diagnostic Classic same-machine comparison bundle.

The screenshots remain the evidence.  This tool deliberately does not turn
pixel similarity into a fidelity PASS: GTK/VCL and Qt Quick rasterize fonts,
borders, and icons differently.  It only produces an overlay, an amplified
absolute difference, and one repeatable page/canvas geometry measurement.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
from datetime import datetime, timezone
from pathlib import Path


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def image_record(path: Path) -> dict[str, object]:
    from PIL import Image

    with Image.open(path) as image:
        width, height = image.size
    return {
        "file": path.name,
        "sha256": sha256(path),
        "width": width,
        "height": height,
    }


def longest_run(bits: list[bool]) -> tuple[int, int, int]:
    best_start = best_end = best_length = 0
    start = 0
    for index, value in enumerate(bits + [False]):
        if value:
            continue
        length = index - start
        if length > best_length:
            best_start, best_end, best_length = start, index - 1, length
        start = index + 1
    return best_start, best_end, best_length


def page_surface_separation(image: Image.Image, left: int, right: int,
                            y: int) -> float:
    """Measure the light page interior against the surrounding canvas.

    Toolbar and ruler separators can have the same bounded horizontal length
    as a page edge once a Sidebar rail narrows the canvas.  A real page edge
    additionally has a light interior below it and a darker canvas outside.
    """

    width, height = image.size
    pixels = image.load()
    sample_y = min(height - 1, y + 4)
    length = right - left + 1
    inset = max(1, length // 4)
    inside = range(left + inset, right - inset + 1)
    # Sample the stable far-left canvas.  The far-right area may contain the
    # Sidebar rail, while pixels immediately beside the page include its
    # antialiased shadow and are not a reliable canvas color.
    outside_left = range(0, max(1, left // 2))

    def mean(indices: object) -> tuple[float, float, float]:
        values = list(indices)
        return tuple(sum(pixels[x, sample_y][channel] for x in values) /
                     len(values) for channel in range(3))

    inside_mean = mean(inside)
    left_mean = mean(outside_left)
    return max(abs(inside_mean[channel] - left_mean[channel])
               for channel in range(3))


def detect_page_top(image: Image.Image, search_start_y: int = 100) -> dict[str, int]:
    """Locate the controlled Writer page's long horizontal top edge.

    Both reference captures have a light page surrounded by a darker canvas.
    The page edge is the first long vertical-color discontinuity that leaves
    margins on both sides.  Requiring those margins rejects toolbar/ruler
    separators that span nearly the whole client. A measured viewport start
    also excludes a backend's page-width ruler from the search.
    """

    rgb = image.convert("RGB")
    width, height = rgb.size
    pixels = rgb.load()
    search_end_y = min(height - 1, 450)
    if type(search_start_y) is not int or not 0 <= search_start_y < search_end_y:
        raise ValueError("pageSearchStartY must be a captured pixel row in the search range")
    for y in range(search_start_y, search_end_y):
        edge = [
            max(abs(pixels[x, y][channel] - pixels[x, y + 1][channel])
                for channel in range(3)) > 25
            for x in range(width)
        ]
        left, right, length = longest_run(edge)
        # The controlled 100% Writer page is about 80% of the capture width.
        # At DPR2 the ruler band can leave Sidebar margins yet still span
        # roughly 83.4%, so accepting it would report the ruler top as the
        # page edge.  Keep a small allowance around the measured page ratio
        # while rejecting that wider, structurally different band.
        if (width * 0.50 <= length <= width * 0.82
                and left >= width * 0.05 and right <= width * 0.95
                and page_surface_separation(rgb, left, right, y) >= 10):
            return {"x": left, "y": y, "width": length}
    raise ValueError("controlled Writer page top edge was not found")


def capture_scale(provenance: dict[str, object], side: str) -> float:
    """Return the explicit captured-pixel to logical-pixel scale.

    An X11 client image and a Qt screenshot can have identical pixel dimensions
    while representing different logical viewport sizes.  Requiring this value
    keeps a desktop output scale from being mistaken for document zoom.
    """

    try:
        value = float(provenance[side]["captureScale"])  # type: ignore[index]
    except (KeyError, TypeError, ValueError) as error:
        raise ValueError(
            f"provenance {side}.captureScale must be an explicit positive number"
        ) from error
    if not math.isfinite(value) or value <= 0:
        raise ValueError(
            f"provenance {side}.captureScale must be an explicit positive number"
        )
    return value


def logical_geometry(geometry: dict[str, int], scale: float) -> dict[str, float]:
    return {key: round(value / scale, 4) for key, value in geometry.items()}


def geometry_delta(reference: dict[str, float], modern: dict[str, float]) -> dict[str, float]:
    return {
        key: round(modern[key] - reference[key], 4)
        for key in ("x", "y", "width")
    }


def main() -> int:
    from PIL import Image, ImageChops, ImageEnhance, ImageStat

    parser = argparse.ArgumentParser()
    parser.add_argument("reference", type=Path)
    parser.add_argument("modern", type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--provenance", required=True, type=Path,
                        help="JSON facts without personal paths or credentials")
    args = parser.parse_args()

    provenance = json.loads(args.provenance.read_text())
    reference_scale = capture_scale(provenance, "reference")
    modern_scale = capture_scale(provenance, "modern")
    output = args.output_dir
    output.mkdir(parents=True, exist_ok=True)

    reference = Image.open(args.reference).convert("RGB")
    modern = Image.open(args.modern).convert("RGB")
    if reference.size != modern.size:
        raise ValueError(
            f"capture sizes differ: reference={reference.size}, modern={modern.size}")

    reference_path = output / "reference.png"
    modern_path = output / "modern.png"
    overlay_path = output / "overlay.png"
    diff_path = output / "diff.png"
    reference.save(reference_path)
    modern.save(modern_path)
    Image.blend(reference, modern, 0.5).save(overlay_path)
    raw_diff = ImageChops.difference(reference, modern)
    ImageEnhance.Contrast(raw_diff).enhance(2.0).save(diff_path)

    reference_search_y = provenance["reference"].get("pageSearchStartY", 100)
    modern_search_y = provenance["modern"].get("pageSearchStartY", 100)
    reference_page = detect_page_top(reference, reference_search_y)
    modern_page = detect_page_top(modern, modern_search_y)
    reference_logical = logical_geometry(reference_page, reference_scale)
    modern_logical = logical_geometry(modern_page, modern_scale)
    reference_viewport = {
        "width": round(reference.width / reference_scale, 4),
        "height": round(reference.height / reference_scale, 4),
    }
    modern_viewport = {
        "width": round(modern.width / modern_scale, 4),
        "height": round(modern.height / modern_scale, 4),
    }
    reference_center_offset = round(
        reference_logical["x"] + reference_logical["width"] / 2
        - reference_viewport["width"] / 2, 4)
    modern_center_offset = round(
        modern_logical["x"] + modern_logical["width"] / 2
        - modern_viewport["width"] / 2, 4)
    mean_difference = ImageStat.Stat(raw_diff).mean
    manifest = {
        "schema": 2,
        "generatedAt": datetime.now(timezone.utc).isoformat(),
        "qualification": "Classic same-machine visual reference preflight",
        "result": "PASS",
        "pixelDifferenceIsDiagnosticOnly": True,
        "provenance": provenance,
        "images": {
            name: image_record(path)
            for name, path in (
                ("reference", reference_path),
                ("modern", modern_path),
                ("overlay", overlay_path),
                ("diff", diff_path),
            )
        },
        "geometry": {
            "controlledPageTopEdge": {
                "reference": reference_page,
                "modern": modern_page,
                "searchStartY": {"reference": reference_search_y, "modern": modern_search_y},
                "delta": {
                    "x": modern_page["x"] - reference_page["x"],
                    "y": modern_page["y"] - reference_page["y"],
                    "width": modern_page["width"] - reference_page["width"],
                },
                "units": "captured pixels before output-scale normalization",
                "method": "first long horizontal vertical-color discontinuity with side margins",
            },
            "normalizedLogicalPageTopEdge": {
                "reference": reference_logical,
                "modern": modern_logical,
                "delta": geometry_delta(reference_logical, modern_logical),
                "captureScale": {
                    "reference": reference_scale,
                    "modern": modern_scale,
                },
                "logicalViewport": {
                    "reference": reference_viewport,
                    "modern": modern_viewport,
                },
                "horizontalCenterOffset": {
                    "reference": reference_center_offset,
                    "modern": modern_center_offset,
                    "delta": round(modern_center_offset - reference_center_offset, 4),
                },
                "units": "logical pixels after explicit capture-scale normalization",
            }
        },
        "diagnostic": {
            "meanAbsoluteChannelDifference": [round(value, 4) for value in mean_difference],
            "interpretation": "diagnostic only; different UI toolkits make raw pixel equality invalid",
        },
    }
    manifest_path = output / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
    print(json.dumps({
        "manifest": str(manifest_path),
        "referencePageTop": reference_page,
        "modernPageTop": modern_page,
        "delta": manifest["geometry"]["controlledPageTopEdge"]["delta"],
        "normalizedLogical": manifest["geometry"]["normalizedLogicalPageTopEdge"],
    }, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
