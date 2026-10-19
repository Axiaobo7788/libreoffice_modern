#!/usr/bin/env python3
"""Verify a bounded Writer special-whitespace save/history workflow."""

import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
PARAGRAPH = f"{{{TEXT}}}p"
CHARACTERS = {
    "non-breaking-space": "\u00a0",
    "non-breaking-hyphen": "\u2011",
    "soft-hyphen": "\u00ad",
}


def inspect(path: Path, character: str) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    paragraphs = [
        "".join(paragraph.itertext())
        for paragraph in root.findall(f".//{PARAGRAPH}")
    ]
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "count": sum(text.count(character) for text in paragraphs),
        "paragraphs": paragraphs,
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("kind", choices=sorted(CHARACTERS))
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    character = CHARACTERS[args.kind]
    result = {
        name: inspect(getattr(args, name), character)
        for name in ("baseline", "applied", "undo", "redo", "reopened")
    }
    for name in ("baseline", "undo"):
        assert result[name]["count"] == 0, result[name]
    for name in ("applied", "redo", "reopened"):
        assert result[name]["count"] == 1, result[name]
    expected = result["baseline"]["paragraphs"]
    assert expected, result["baseline"]
    for name, item in result.items():
        normalized = [text.replace(character, "") for text in item["paragraphs"]]
        assert normalized == expected, (name, item, expected)
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
