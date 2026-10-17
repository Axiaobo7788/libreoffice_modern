#!/usr/bin/env python3
"""Verify update/Undo/Redo/save/reopen for an owned stale Writer TOC."""

import argparse
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


NS = {"text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0"}


def inspect(path: Path, toc_heading: str):
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    tables = root.findall(".//text:table-of-content", NS)
    assert len(tables) == 1, f"{path}: expected one table of contents"
    toc = " ".join(tables[0].itertext())
    body_headings = ["".join(node.itertext()).strip()
                     for node in root.findall(".//text:h", NS)]
    assert toc_heading in toc, f"{path}: TOC missing {toc_heading!r}"
    other = "Chapter Delta 中文" if "Gamma" in toc_heading else "Chapter Gamma 中文"
    assert other not in toc, f"{path}: TOC unexpectedly contains {other!r}"
    assert "Chapter Delta 中文" in body_headings, (
        f"{path}: controlled body heading is not Delta")


parser = argparse.ArgumentParser()
parser.add_argument("stale", type=Path)
parser.add_argument("updated", type=Path)
parser.add_argument("undone", type=Path)
parser.add_argument("redone", type=Path)
parser.add_argument("reopened", type=Path)
args = parser.parse_args()

inspect(args.stale, "Chapter Gamma 中文")
inspect(args.updated, "Chapter Delta 中文")
inspect(args.undone, "Chapter Gamma 中文")
inspect(args.redone, "Chapter Delta 中文")
inspect(args.reopened, "Chapter Delta 中文")
