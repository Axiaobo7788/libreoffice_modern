#!/usr/bin/env python3
"""Verify the controlled literal Replace result in persisted ODT content."""

from __future__ import annotations

import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def fail(message: str) -> None:
    raise SystemExit(f"FAIL: {message}")


def main() -> None:
    if len(sys.argv) != 3:
        fail("usage: verify_literal_replace.py result.odt expected-paragraph")
    path = Path(sys.argv[1])
    expected = sys.argv[2]
    if not path.is_file():
        fail(f"missing ODT: {path}")
    try:
        with zipfile.ZipFile(path) as archive:
            content = archive.read("content.xml")
            mimetype = archive.read("mimetype")
    except (OSError, KeyError, zipfile.BadZipFile) as error:
        fail(f"invalid ODT package: {error}")
    if mimetype != b"application/vnd.oasis.opendocument.text":
        fail("unexpected ODT mimetype")
    try:
        root = ElementTree.fromstring(content)
    except ElementTree.ParseError as error:
        fail(f"invalid content.xml: {error}")
    paragraphs = [
        "".join(node.itertext())
        for node in root.iter(f"{{{TEXT_NS}}}p")
    ]
    if paragraphs.count(expected) != 1:
        fail(f"expected one exact replaced paragraph, got {paragraphs!r}")
    if any("Alpha alpha 中文查找 Alpha omega 中文查找." == item
           for item in paragraphs):
        fail("original controlled paragraph survived replacement")
    print("PASS: one literal match persisted; unrelated paragraph text retained")


if __name__ == "__main__":
    main()
