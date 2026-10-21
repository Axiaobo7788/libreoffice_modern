#!/usr/bin/env python3
"""Independent saved-content oracle for automatic spellcheck."""

import sys
from pathlib import Path
from zipfile import ZipFile


def content(path: Path) -> bytes:
    with ZipFile(path) as archive:
        return archive.read("content.xml")


if len(sys.argv) != 3:
    raise SystemExit("Expected control and spellchecked ODT paths")

control, spellchecked = map(Path, sys.argv[1:])
if content(control) != content(spellchecked):
    raise SystemExit("Automatic spellcheck changed saved content.xml")

print("PASS: automatic spellcheck preserves exact saved content.xml")
