#!/usr/bin/env python3
"""Verify TOC title edit, Undo/Redo, save, and reopen."""

import argparse
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


NS = {"text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0"}


def title(path: Path) -> str:
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    tables = root.findall(".//text:table-of-content", NS)
    assert len(tables) == 1, f"{path}: expected one table of contents"
    template = tables[0].find(".//text:index-title-template", NS)
    assert template is not None, f"{path}: missing TOC title template"
    return "".join(template.itertext())


parser = argparse.ArgumentParser()
parser.add_argument("baseline", type=Path)
parser.add_argument("edited", type=Path)
parser.add_argument("undone", type=Path)
parser.add_argument("redone", type=Path)
parser.add_argument("reopened", type=Path)
parser.add_argument("--expected", required=True)
args = parser.parse_args()

assert title(args.baseline) == "Table of Contents"
assert title(args.undone) == "Table of Contents"
for path in (args.edited, args.redone, args.reopened):
    assert title(path) == args.expected, (
        f"{path}: expected {args.expected!r}, got {title(path)!r}")
