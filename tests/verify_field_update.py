#!/usr/bin/env python3
"""Inspect the controlled bookmark source and cached Writer field text."""

import argparse
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
TARGET = "LM_FieldTarget"


def inspect(path: Path) -> tuple[str, str]:
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    starts = [node for node in root.iter(f"{{{TEXT}}}bookmark-start")
              if node.get(f"{{{TEXT}}}name") == TARGET]
    ends = [node for node in root.iter(f"{{{TEXT}}}bookmark-end")
            if node.get(f"{{{TEXT}}}name") == TARGET]
    refs = [node for node in root.iter(f"{{{TEXT}}}bookmark-ref")
            if node.get(f"{{{TEXT}}}ref-name") == TARGET]
    assert len(starts) == len(ends) == len(refs) == 1, (
        path, len(starts), len(ends), len(refs))
    assert refs[0].get(f"{{{TEXT}}}reference-format") == "text", path

    # The controlled fixture keeps the range in one paragraph with no nested
    # nodes. ElementTree exposes its text after bookmark-start as tail text.
    target = (starts[0].tail or "").strip()
    reference = "".join(refs[0].itertext()).strip()
    return target, reference


parser = argparse.ArgumentParser()
parser.add_argument("path", type=Path)
parser.add_argument("--target", required=True)
parser.add_argument("--reference", required=True)
args = parser.parse_args()

actual = inspect(args.path)
expected = (args.target, args.reference)
assert actual == expected, (args.path, actual, expected)
print({"path": str(args.path), "target": actual[0],
       "reference": actual[1]})
