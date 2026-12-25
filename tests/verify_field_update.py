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

    # Writer may normalize edited text inside the bookmark into nested spans.
    # Read all text between the named start/end markers in document order;
    # relying on bookmark-start.tail would silently truncate such content.
    collecting = False
    target_parts: list[str] = []

    def collect(node: ET.Element) -> None:
        nonlocal collecting
        if (node.tag == f"{{{TEXT}}}bookmark-start" and
                node.get(f"{{{TEXT}}}name") == TARGET):
            collecting = True
        elif (node.tag == f"{{{TEXT}}}bookmark-end" and
              node.get(f"{{{TEXT}}}name") == TARGET):
            collecting = False
            return
        if collecting and node.text:
            target_parts.append(node.text)
        for child in node:
            collect(child)
            if collecting and child.tail:
                target_parts.append(child.tail)

    collect(root)
    target = "".join(target_parts).strip()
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
