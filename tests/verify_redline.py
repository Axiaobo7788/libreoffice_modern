#!/usr/bin/env python3
"""Verify persisted bounded tracked-change decisions in controlled ODT files."""

import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def main() -> int:
    modes = {
        "accept", "reject", "bulk-accept", "bulk-reject",
        "next-accept-first", "next-reject-first",
        "next-accept-last", "next-reject-last",
    }
    if len(sys.argv) != 3 or sys.argv[1] not in modes:
        raise SystemExit(
            "usage: verify_redline.py "
            "accept|reject|bulk-accept|bulk-reject|"
            "next-accept-first|next-reject-first|"
            "next-accept-last|next-reject-last DOCUMENT.odt"
        )
    mode, path = sys.argv[1], Path(sys.argv[2])
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    changed = root.findall(f".//{{{TEXT_NS}}}changed-region")
    starts = root.findall(f".//{{{TEXT_NS}}}change-start")
    ends = root.findall(f".//{{{TEXT_NS}}}change-end")
    next_mode = mode.startswith("next-")
    expected_markup = 1 if next_mode else 0
    if (len(changed), len(starts), len(ends)) != (expected_markup,) * 3:
        raise SystemExit(
            f"unexpected tracked markup: regions={len(changed)} "
            f"starts={len(starts)} ends={len(ends)} expected={expected_markup}"
        )
    text = "".join(root.itertext())
    if next_mode:
        markers = ["LM_BULK_REVISION_START_41D2", "LM_BULK_REVISION_END_A9C7"]
        present = [marker in text for marker in markers]
        expected = [True, True] if "-accept-" in mode else None
    else:
        markers = (
            ["LM_TRACKED_REVISION_7D3C"]
            if not mode.startswith("bulk-")
            else ["LM_BULK_REVISION_START_41D2", "LM_BULK_REVISION_END_A9C7"]
        )
        present = [marker in text for marker in markers]
        expected = [mode.endswith("accept")] * len(markers)
    valid = (present == expected if expected is not None
             else present.count(True) == 1 and present.count(False) == 1)
    if not valid:
        raise SystemExit(
            f"unexpected final text for {mode}: tracked markers present={present} "
            f"expected={expected}"
        )
    print(f"VERIFIED {mode}: no tracked markup; tracked markers present={present}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
