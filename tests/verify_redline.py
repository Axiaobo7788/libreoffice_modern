#!/usr/bin/env python3
"""Verify persisted bounded tracked-change decisions in controlled ODT files."""

import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def main() -> int:
    modes = {"accept", "reject", "bulk-accept", "bulk-reject"}
    if len(sys.argv) != 3 or sys.argv[1] not in modes:
        raise SystemExit(
            "usage: verify_redline.py "
            "accept|reject|bulk-accept|bulk-reject DOCUMENT.odt"
        )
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
    markers = (
        ["LM_TRACKED_REVISION_7D3C"]
        if not mode.startswith("bulk-")
        else ["LM_BULK_REVISION_START_41D2", "LM_BULK_REVISION_END_A9C7"]
    )
    present = [marker in text for marker in markers]
    expected = mode.endswith("accept")
    if any(value != expected for value in present):
        raise SystemExit(
            f"unexpected final text for {mode}: tracked markers present={present}"
        )
    print(f"VERIFIED {mode}: no tracked markup; tracked markers present={present}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
