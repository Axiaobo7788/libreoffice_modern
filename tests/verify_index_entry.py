#!/usr/bin/env python3
import sys
import zipfile
import xml.etree.ElementTree as ET


TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: str, expected_mark: bool) -> None:
    with zipfile.ZipFile(path) as package:
        root = ET.fromstring(package.read("content.xml"))
    starts = root.findall(f".//{{{TEXT}}}alphabetical-index-mark-start")
    ends = root.findall(f".//{{{TEXT}}}alphabetical-index-mark-end")
    if expected_mark:
        if len(starts) != 1 or len(ends) != 1:
            raise SystemExit(
                f"{path}: expected one paired alphabetical index mark, "
                f"got {len(starts)} start and {len(ends)} end"
            )
        start_id = starts[0].get(f"{{{TEXT}}}id")
        end_id = ends[0].get(f"{{{TEXT}}}id")
        if not start_id or start_id != end_id:
            raise SystemExit(f"{path}: alphabetical index mark ids are not paired")
    elif starts or ends:
        raise SystemExit(f"{path}: baseline/Undo retained an index mark")
    if "Alpha formatting sample." not in "".join(root.itertext()):
        raise SystemExit(f"{path}: selected document text changed unexpectedly")


if len(sys.argv) != 6:
    raise SystemExit("usage: verify_index_entry.py baseline applied undo redo reopened")

inspect(sys.argv[1], False)
inspect(sys.argv[2], True)
inspect(sys.argv[3], False)
inspect(sys.argv[4], True)
inspect(sys.argv[5], True)
print("PASS: selected text has one paired alphabetical index mark across Undo/Redo/save/reopen")
