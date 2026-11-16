#!/usr/bin/env python3
"""Verify the effective page-column count in controlled ODF snapshots."""

import sys
import zipfile
import xml.etree.ElementTree as ET

FO = "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"
STYLE = "urn:oasis:names:tc:opendocument:xmlns:style:1.0"


def page_column_count(path: str) -> int:
    with zipfile.ZipFile(path) as package:
        root = ET.fromstring(package.read("styles.xml"))
    counts = []
    for columns in root.findall(f".//{{{STYLE}}}columns"):
        value = columns.get(f"{{{FO}}}column-count")
        if value is not None:
            counts.append(int(value))
    # A page layout without style:columns is the ODF one-column default.
    return max(counts, default=1)


def main() -> int:
    if len(sys.argv) < 3 or (len(sys.argv) - 1) % 2:
        print("usage: verify_page_columns.py FILE COUNT [FILE COUNT ...]",
              file=sys.stderr)
        return 2
    for index in range(1, len(sys.argv), 2):
        path = sys.argv[index]
        expected = int(sys.argv[index + 1])
        actual = page_column_count(path)
        if actual != expected:
            print(f"{path}: expected {expected} page columns, found {actual}",
                  file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
