#!/usr/bin/env python3
"""Independent ODF oracle for the bounded selected-image resize workflow."""

import hashlib
import io
import json
import re
import sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile

from PIL import Image


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "draw": "urn:oasis:names:tc:opendocument:xmlns:drawing:1.0",
    "svg": "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0",
    "xlink": "http://www.w3.org/1999/xlink",
}


def length_inches(value):
    match = re.fullmatch(r"([0-9]+(?:\.[0-9]+)?)(in|cm|mm|pt)", value or "")
    assert match, value
    amount = float(match.group(1))
    return amount * {"in": 1.0, "cm": 1 / 2.54,
                     "mm": 1 / 25.4, "pt": 1 / 72.0}[match.group(2)]


def inspect(path):
    with ZipFile(path) as archive:
        content = E.fromstring(archive.read("content.xml"))
        body = content.find("office:body/office:text", NS)
        assert body is not None
        frames = body.findall(".//draw:frame", NS)
        assert len(frames) == 1, (path, len(frames))
        frame = frames[0]
        image = frame.find("draw:image", NS)
        assert image is not None
        href = image.get("{" + NS["xlink"] + "}href")
        assert href and href.startswith("Pictures/")
        assert ".." not in Path(href).parts
        raw = archive.read(href)
        with Image.open(io.BytesIO(raw)) as decoded:
            decoded.load()
            pixels = hashlib.sha256(decoded.convert("RGBA").tobytes()).hexdigest()
        width = frame.get("{" + NS["svg"] + "}width")
        height = frame.get("{" + NS["svg"] + "}height")
        return {
            "text": ["".join(node.itertext())
                     for node in body.findall("text:p", NS)],
            "anchor": frame.get("{" + NS["text"] + "}anchor-type"),
            "width": width,
            "height": height,
            "widthInches": length_inches(width),
            "heightInches": length_inches(height),
            "imageBytes": hashlib.sha256(raw).hexdigest(),
            "pixels": pixels,
        }


def main():
    baseline_path, applied_path, undo_path, redo_path, reopen_path = sys.argv[1:]
    paths = (baseline_path, applied_path, undo_path, redo_path, reopen_path)
    baseline, applied, undone, redone, reopened = map(inspect, paths)

    assert applied["widthInches"] < baseline["widthInches"]
    assert applied["heightInches"] < baseline["heightInches"]
    assert baseline["widthInches"] - applied["widthInches"] > 0.45
    assert baseline["heightInches"] - applied["heightInches"] > 0.20
    assert (undone["width"], undone["height"]) == (
        baseline["width"], baseline["height"])
    assert (redone["width"], redone["height"]) == (
        applied["width"], applied["height"])
    assert (reopened["width"], reopened["height"]) == (
        applied["width"], applied["height"])
    for actual in (applied, undone, redone, reopened):
        assert actual["text"] == baseline["text"]
        assert actual["anchor"] == baseline["anchor"]
        assert actual["imageBytes"] == baseline["imageBytes"]
        assert actual["pixels"] == baseline["pixels"]

    print(json.dumps({
        "status": "PASS bounded image resize/history/body/PNG checks",
        "scope": "Controlled Writer image; public LOK graphic-selection drag; independent ODF geometry and embedded-pixel oracle",
        "checks": [
            {
                "file": Path(path).name,
                "width": data["width"],
                "height": data["height"],
                "sha256": hashlib.sha256(Path(path).read_bytes()).hexdigest(),
            }
            for path, data in zip(paths, (baseline, applied, undone, redone, reopened))
        ],
    }, ensure_ascii=False))


if __name__ == "__main__":
    main()
