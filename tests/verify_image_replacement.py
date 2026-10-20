#!/usr/bin/env python3
"""Inspect the bounded selected-image replacement contract in controlled ODTs."""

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


def png_identity(raw):
    with Image.open(io.BytesIO(raw)) as image:
        image.load()
        return {
            "size": image.size,
            "pixels": hashlib.sha256(image.convert("RGBA").tobytes()).hexdigest(),
            "bytes": hashlib.sha256(raw).hexdigest(),
        }


def inspect_odt(path):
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
        return {
            "text": ["".join(node.itertext())
                     for node in body.findall("text:p", NS)],
            "anchor": frame.get("{" + NS["text"] + "}anchor-type"),
            "geometry": dict(frame.attrib),
            "image": png_identity(archive.read(href)),
        }


def main():
    (original_png_path, replacement_png_path, applied_path, baseline_path,
     undo_path, redo_path, reopened_path) = sys.argv[1:]

    original_png = png_identity(Path(original_png_path).read_bytes())
    expected_replacement = png_identity(
        Path(replacement_png_path).read_bytes())

    baseline = inspect_odt(baseline_path)
    replaced = inspect_odt(applied_path)
    replacement_png = replaced["image"]
    assert original_png["pixels"] != replacement_png["pixels"]
    assert replacement_png == expected_replacement
    undone = inspect_odt(undo_path)
    redone = inspect_odt(redo_path)
    reopened = inspect_odt(reopened_path)

    assert baseline["image"] == original_png
    assert replaced["image"] == replacement_png
    assert undone["image"] == original_png
    assert redone["image"] == replacement_png
    assert reopened["image"] == replacement_png
    for actual in (replaced, undone, redone, reopened):
        assert actual["text"] == baseline["text"]
        assert actual["anchor"] == baseline["anchor"]
        assert actual["geometry"] == baseline["geometry"]

    print(json.dumps({
        "status": "PASS bounded native image-replacement contract",
        "officialIdentity": ".uno:ChangePicture",
        "replacementTransport": ".uno:InsertGraphic with selected frame",
        "checks": [
            {"file": Path(path).name,
             "sha256": hashlib.sha256(Path(path).read_bytes()).hexdigest(),
             "pixels": data["image"]["pixels"]}
            for path, data in (
                (baseline_path, baseline),
                (applied_path, replaced),
                (undo_path, undone),
                (redo_path, redone),
                (reopened_path, reopened),
            )
        ],
    }, ensure_ascii=False))


if __name__ == "__main__":
    main()
