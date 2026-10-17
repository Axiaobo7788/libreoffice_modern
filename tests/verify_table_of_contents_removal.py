#!/usr/bin/env python3
"""Verify remove/Undo/Redo/save/reopen for an owned Writer TOC."""

import argparse
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


NS = {"text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0"}


def count_tables(path: Path) -> int:
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    return len(root.findall(".//text:table-of-content", NS))


parser = argparse.ArgumentParser()
parser.add_argument("baseline", type=Path)
parser.add_argument("removed", type=Path)
parser.add_argument("undone", type=Path)
parser.add_argument("redone", type=Path)
parser.add_argument("reopened", type=Path)
args = parser.parse_args()

for present in (args.baseline, args.undone):
    assert count_tables(present) == 1, f"{present}: expected one table of contents"
for absent in (args.removed, args.redone, args.reopened):
    assert count_tables(absent) == 0, f"{absent}: table of contents was not removed"
