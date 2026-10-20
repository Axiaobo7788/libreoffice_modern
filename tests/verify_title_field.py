#!/usr/bin/env python3
"""Verify the bounded Writer document-title field workflow."""

import hashlib
import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

DC = "http://purl.org/dc/elements/1.1/"
OFFICE = "urn:oasis:names:tc:opendocument:xmlns:office:1.0"
TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
        meta = archive.read("meta.xml")
    content_root = ET.fromstring(content)
    meta_root = ET.fromstring(meta)
    office_meta = meta_root.find(f"{{{OFFICE}}}meta")
    title = "" if office_meta is None else office_meta.findtext(f"{{{DC}}}title", "")
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "documentTitle": title,
        "fields": ["".join(field.itertext())
                   for field in content_root.findall(f".//{{{TEXT}}}title")],
    }


def main() -> None:
    if len(sys.argv) != 7:
        raise SystemExit(
            "usage: verify_title_field.py expected-title baseline applied undo redo reopened"
        )
    expected = sys.argv[1]
    names = ("baseline", "applied", "undo", "redo", "reopened")
    result = {
        name: inspect(Path(path))
        for name, path in zip(names, sys.argv[2:])
    }
    for phase in result.values():
        assert phase["documentTitle"] == expected, phase
    assert result["baseline"]["fields"] == [], result["baseline"]
    assert result["undo"]["fields"] == [], result["undo"]
    for name in ("applied", "redo", "reopened"):
        assert result[name]["fields"] == [expected], result[name]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
