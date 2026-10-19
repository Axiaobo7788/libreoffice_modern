#!/usr/bin/env python3
"""Verify the bounded Writer column-break save/history workflow."""

import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

FO = "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"
STYLE = "urn:oasis:names:tc:opendocument:xmlns:style:1.0"
TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    column_styles = set()
    for style in root.findall(f".//{{{STYLE}}}style"):
        properties = style.find(f"{{{STYLE}}}paragraph-properties")
        if properties is not None and properties.get(f"{{{FO}}}break-before") == "column":
            column_styles.add(style.get(f"{{{STYLE}}}name"))
    paragraphs = root.findall(f".//{{{TEXT}}}p")
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "columnBreakParagraphs": sum(
            paragraph.get(f"{{{TEXT}}}style-name") in column_styles
            for paragraph in paragraphs
        ),
        "nonEmptyText": [
            text for paragraph in paragraphs
            if (text := "".join(paragraph.itertext()))
        ],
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
        assert result[name]["columnBreakParagraphs"] == 0, result[name]
    for name in ("applied", "redo", "reopened"):
        assert result[name]["columnBreakParagraphs"] == 1, result[name]
    expected = result["baseline"]["nonEmptyText"]
    assert expected, result["baseline"]
    for name, item in result.items():
        assert item["nonEmptyText"] == expected, (name, item, expected)
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
