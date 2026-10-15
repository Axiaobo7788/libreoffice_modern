#!/usr/bin/env python3
"""Verify the bounded default Writer table-of-contents workflow in owned ODTs."""

import argparse
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


NS = {"text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0"}


def text_of(element):
    return "".join(element.itertext()).strip()


def inspect(path: Path, expected: bool):
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    tables = root.findall(".//text:table-of-content", NS)
    assert len(tables) == (1 if expected else 0), (
        f"{path}: expected {int(expected)} TOC, found {len(tables)}")
    if not expected:
        return
    table = tables[0]
    assert table.get(f"{{{NS['text']}}}protected") in ("true", "1"), (
        f"{path}: default TOC is not protected")
    body = table.find("text:index-body", NS)
    assert body is not None, f"{path}: missing TOC index body"
    visible = "\n".join(text_of(p) for p in body.findall(".//text:p", NS))
    position = -1
    for heading in ("Chapter Alpha", "Section Beta", "Chapter Gamma 中文"):
        current = visible.find(heading)
        assert current > position, f"{path}: missing or misordered heading {heading!r}"
        position = current


parser = argparse.ArgumentParser()
parser.add_argument("inserted", type=Path)
parser.add_argument("undone", type=Path)
parser.add_argument("redone", type=Path)
parser.add_argument("reopened", type=Path)
args = parser.parse_args()
inspect(args.inserted, True)
inspect(args.undone, False)
inspect(args.redone, True)
inspect(args.reopened, True)
