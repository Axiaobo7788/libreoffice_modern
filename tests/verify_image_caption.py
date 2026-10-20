#!/usr/bin/env python3
"""Verify the bounded Writer Figure-caption save/undo/redo workflow."""

import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

NS = {
    "draw": "urn:oasis:names:tc:opendocument:xmlns:drawing:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    images = root.findall(".//draw:image", NS)
    sequences = [
        node
        for node in root.findall(".//text:sequence", NS)
        if node.get(f"{{{NS['text']}}}name") == "Figure"
    ]
    paragraphs = []
    for paragraph in root.findall(".//text:p", NS):
        text = "".join(paragraph.itertext()).strip()
        direct_sequences = paragraph.findall("./text:sequence", NS)
        if any(sequence in direct_sequences for sequence in sequences):
            paragraphs.append(text)
    return {
        "path": path.name,
        "image_count": len(images),
        "sequence_count": len(sequences),
        "sequence_values": ["".join(node.itertext()) for node in sequences],
        "sequence_formulas": [
            node.get(f"{{{NS['text']}}}formula", "") for node in sequences
        ],
        "caption_paragraphs": paragraphs,
    }


def main() -> int:
    if len(sys.argv) != 7:
        print(
            "usage: verify_image_caption.py CAPTION BASELINE APPLIED UNDONE REDONE REOPENED",
            file=sys.stderr,
        )
        return 2
    caption = sys.argv[1]
    phases = [inspect(Path(value)) for value in sys.argv[2:]]
    expected_caption = f"Figure 1: {caption}"
    for index, phase in enumerate(phases):
        expected_sequences = 0 if index in (0, 2) else 1
        if phase["image_count"] != 1:
            raise AssertionError(f"{phase['path']}: expected one embedded image")
        if phase["sequence_count"] != expected_sequences:
            raise AssertionError(
                f"{phase['path']}: expected {expected_sequences} Figure sequence"
            )
        if expected_sequences:
            if phase["sequence_values"] != ["1"]:
                raise AssertionError(f"{phase['path']}: wrong Figure sequence value")
            if phase["sequence_formulas"] != ["ooow:Figure+1"]:
                raise AssertionError(f"{phase['path']}: wrong Figure sequence formula")
            if phase["caption_paragraphs"] != [expected_caption]:
                raise AssertionError(
                    f"{phase['path']}: wrong caption paragraph "
                    f"{phase['caption_paragraphs']!r}"
                )
        elif phase["caption_paragraphs"]:
            raise AssertionError(f"{phase['path']}: unexpected Figure caption")
    print(json.dumps({"caption": expected_caption, "phases": phases}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
