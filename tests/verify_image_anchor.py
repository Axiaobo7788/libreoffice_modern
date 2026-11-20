#!/usr/bin/env python3
"""Bounded selected-image anchor oracle; no current-state or layout claim."""
import hashlib
import io
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile

from PIL import Image

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "draw": "urn:oasis:names:tc:opendocument:xmlns:drawing:1.0",
    "xlink": "http://www.w3.org/1999/xlink",
}


def inspect(path, expected_images=1):
    with ZipFile(path) as archive:
        content = E.fromstring(archive.read("content.xml"))
        body = content.find("office:body/office:text", NS)
        assert body is not None
        paragraphs = ["".join(node.itertext())
                      for node in body.findall("text:p", NS)]
        frames = body.findall(".//draw:frame", NS)
        assert len(frames) == expected_images, (path, len(frames))
        if not frames:
            return {"text": paragraphs}
        frame = frames[0]
        image = frame.find("draw:image", NS)
        assert image is not None
        href = image.get("{" + NS["xlink"] + "}href")
        assert href and href.startswith("Pictures/")
        assert ".." not in Path(href).parts
        raw = archive.read(href)
        with Image.open(io.BytesIO(raw)) as decoded:
            decoded.load()
            pixels = (decoded.size,
                      hashlib.sha256(decoded.convert("RGBA").tobytes()).hexdigest())
        return {
            "text": paragraphs,
            "anchor": frame.get("{" + NS["text"] + "}anchor-type"),
            "imageBytes": hashlib.sha256(raw).hexdigest(),
            "pixels": pixels,
        }


def verify_clipboard(baseline_path, ordinary_path, bitmap_path):
    baseline = inspect(baseline_path, expected_images=0)
    with Image.open(sys.stdin.buffer) as expected:
        expected_pixels = (expected.size,
                           hashlib.sha256(expected.convert("RGBA").tobytes()).hexdigest())
    for path, anchor in ((ordinary_path, "as-char"), (bitmap_path, "char")):
        result = inspect(path)
        assert result["anchor"] == anchor, (path, result["anchor"], anchor)
        assert result["text"] == baseline["text"], path
        assert result["pixels"] == expected_pixels, path


def main():
    if sys.argv[1] == "--clipboard":
        verify_clipboard(*sys.argv[2:])
        return
    mode, baseline_path, applied_path, undo_path, redo_path, reopen_path = sys.argv[1:]
    target = {"paragraph": "paragraph", "character": "char",
              "as-character": "as-char"}[mode]
    baseline = inspect(baseline_path)
    applied = inspect(applied_path)
    undone = inspect(undo_path)
    redone = inspect(redo_path)
    reopened = inspect(reopen_path)
    assert baseline["anchor"] != target, (mode, baseline["anchor"])
    assert applied["anchor"] == target
    assert undone["anchor"] == baseline["anchor"]
    assert redone["anchor"] == target
    assert reopened["anchor"] == target
    for actual in (applied, undone, redone, reopened):
        assert actual["text"] == baseline["text"]
        assert actual["imageBytes"] == baseline["imageBytes"]
        assert actual["pixels"] == baseline["pixels"]
    checks = []
    for path, data in zip(
            (baseline_path, applied_path, undo_path, redo_path, reopen_path),
            (baseline, applied, undone, redone, reopened)):
        checks.append({"file": Path(path).name, "anchor": data["anchor"],
                       "sha256": hashlib.sha256(Path(path).read_bytes()).hexdigest()})
    print(json.dumps({
        "status": "PASS bounded image-anchor/history/body/PNG checks",
        "scope": "Controlled embedded PNG and three official action-only slots; current checked state and arbitrary layout fidelity remain PARKED",
        "mode": mode,
        "checks": checks,
    }, ensure_ascii=False))


if __name__ == "__main__":
    main()
