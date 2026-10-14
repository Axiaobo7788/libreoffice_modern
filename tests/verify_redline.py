#!/usr/bin/env python3
"""Verify persisted bounded tracked-change decisions in controlled ODT files."""

import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def main() -> int:
    if len(sys.argv) != 3 or sys.argv[1] not in {"accept", "reject"}:
        raise SystemExit("usage: verify_redline.py accept|reject DOCUMENT.odt")
    mode, path = sys.argv[1], Path(sys.argv[2])
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    changed = root.findall(f".//{{{TEXT_NS}}}changed-region")
    starts = root.findall(f".//{{{TEXT_NS}}}change-start")
    ends = root.findall(f".//{{{TEXT_NS}}}change-end")
    if changed or starts or ends:
        raise SystemExit(
            f"tracked markup remains: regions={len(changed)} "
            f"starts={len(starts)} ends={len(ends)}"
        )
    text = "".join(root.itertext())
    marker = "LM_TRACKED_REVISION_7D3C"
    has_marker = marker in text
    if has_marker != (mode == "accept"):
        raise SystemExit(
            f"unexpected final text for {mode}: tracked marker present={has_marker}"
        )
    print(f"VERIFIED {mode}: no tracked markup; tracked marker present={has_marker}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
