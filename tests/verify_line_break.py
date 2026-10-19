#!/usr/bin/env python3
"""Verify the bounded Writer manual line-break save/history workflow."""

import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
LINE_BREAK = f"{{{TEXT}}}line-break"
PARAGRAPH = f"{{{TEXT}}}p"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    paragraphs = root.findall(f".//{PARAGRAPH}")
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "lineBreaks": len(root.findall(f".//{LINE_BREAK}")),
        "paragraphs": ["".join(paragraph.itertext()) for paragraph in paragraphs],
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    result = {
        name: inspect(getattr(args, name))
        for name in ("baseline", "applied", "undo", "redo", "reopened")
    }
    for name in ("baseline", "undo"):
        assert result[name]["lineBreaks"] == 0, result[name]
    for name in ("applied", "redo", "reopened"):
        assert result[name]["lineBreaks"] == 1, result[name]
    expected = result["baseline"]["paragraphs"]
    assert expected, result["baseline"]
    for name, item in result.items():
        assert item["paragraphs"] == expected, (name, item, expected)
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
