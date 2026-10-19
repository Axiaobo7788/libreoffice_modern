#!/usr/bin/env python3
"""Independent saved-content oracle for the owned literal Find All workflow."""

import sys
from pathlib import Path
from zipfile import ZipFile
import xml.etree.ElementTree as ET


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}
EXPECTED = "Alpha alpha 中文查找 Alpha omega 中文查找."


def content(path: Path) -> bytes:
    with ZipFile(path) as archive:
        return archive.read("content.xml")


if len(sys.argv) != 3:
    raise SystemExit("Expected baseline and searched ODT paths")

baseline_path, searched_path = map(Path, sys.argv[1:])
baseline = content(baseline_path)
searched = content(searched_path)
for path, payload in ((baseline_path, baseline), (searched_path, searched)):
    body = ET.fromstring(payload).find("office:body/office:text", NS)
    paragraphs = [
        "".join(paragraph.itertext())
        for paragraph in body.findall("text:p", NS)
    ]
    if paragraphs != [EXPECTED]:
        raise SystemExit(
            f"{path.name}: saved Find All body mismatch: {paragraphs!r}"
        )
if baseline != searched:
    raise SystemExit("Find All changed saved content.xml or its formatting")
print("PASS: literal Find All preserves exact saved content.xml")
