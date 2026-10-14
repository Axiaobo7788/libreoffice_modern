#!/usr/bin/env python3
"""Verify the bounded Writer bookmark insertion/save/history workflow."""
import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    names = []
    for tag in ("bookmark", "bookmark-start"):
        names.extend(node.attrib.get(f"{{{TEXT}}}name", "")
                     for node in root.findall(f".//{{{TEXT}}}{tag}"))
    return {"file": path.name,
            "contentSha256": hashlib.sha256(content).hexdigest(),
            "bookmarks": names}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("name")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    result = {phase: inspect(getattr(args, phase))
              for phase in ("baseline", "applied", "undo", "redo", "reopened")}
    assert result["baseline"]["bookmarks"] == [], result["baseline"]
    assert result["undo"]["bookmarks"] == [], result["undo"]
    for phase in ("applied", "redo", "reopened"):
        assert result[phase]["bookmarks"] == [args.name], result[phase]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
