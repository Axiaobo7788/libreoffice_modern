#!/usr/bin/env python3
"""Verify the bounded Writer exact-bookmark deletion workflow."""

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
    paragraphs = ["".join(node.itertext())
                  for node in root.findall(f".//{{{TEXT}}}p")]
    paragraph_bytes = "\0".join(paragraphs).encode("utf-8")
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "paragraphCount": len(paragraphs),
        "paragraphTextSha256": hashlib.sha256(paragraph_bytes).hexdigest(),
        "bookmarks": names,
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("target")
    parser.add_argument("prefix_neighbor")
    parser.add_argument("unrelated")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("deleted", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()

    result = {phase: inspect(getattr(args, phase))
              for phase in ("baseline", "deleted", "undo", "redo",
                            "reopened")}
    baseline = [args.target, args.prefix_neighbor, args.unrelated]
    retained = [args.prefix_neighbor, args.unrelated]
    assert result["baseline"]["bookmarks"] == baseline, result["baseline"]
    assert result["undo"]["bookmarks"] == baseline, result["undo"]
    for phase in ("deleted", "redo", "reopened"):
        assert result[phase]["bookmarks"] == retained, result[phase]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["deleted"]["contentSha256"] == result["redo"]["contentSha256"]
    # LibreOffice may legitimately canonicalize package XML on a later Save,
    # so reopen persistence uses a visible-text semantic oracle rather than an
    # unsupported byte-stability assumption. Deleting a bookmark must not
    # change any controlled paragraph in any phase.
    expected_count = result["baseline"]["paragraphCount"]
    expected_text = result["baseline"]["paragraphTextSha256"]
    for phase in ("deleted", "undo", "redo", "reopened"):
        assert result[phase]["paragraphCount"] == expected_count, result[phase]
        assert result[phase]["paragraphTextSha256"] == expected_text, result[phase]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
