#!/usr/bin/env python3
"""Independent saved-content oracle for one bounded spelling correction."""

import sys
from pathlib import Path
from zipfile import ZipFile


if len(sys.argv) != 4:
    raise SystemExit("Expected ODT path, original word and replacement word")

document, original, replacement = Path(sys.argv[1]), sys.argv[2], sys.argv[3]
with ZipFile(document) as archive:
    content = archive.read("content.xml").decode("utf-8")

if original in content:
    raise SystemExit(f"Original misspelling remains in content.xml: {original}")
if replacement not in content:
    raise SystemExit(f"Expected correction is absent from content.xml: {replacement}")

print("PASS: saved content contains the bounded spelling correction")
