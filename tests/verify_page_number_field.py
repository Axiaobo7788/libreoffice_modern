#!/usr/bin/env python3
"""Verify the bounded Writer automatic page-number field workflow."""
import hashlib
import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    fields = []
    for field in root.findall(f".//{{{TEXT}}}page-number"):
        fields.append({
            "selectPage": field.attrib.get(f"{{{TEXT}}}select-page"),
            "value": "".join(field.itertext()),
        })
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "fields": fields,
    }


def main() -> None:
    if len(sys.argv) != 6:
        raise SystemExit(
            "usage: verify_page_number_field.py baseline applied undo redo reopened"
        )
    names = ("baseline", "applied", "undo", "redo", "reopened")
    result = {name: inspect(Path(path)) for name, path in zip(names, sys.argv[1:])}
    assert result["baseline"]["fields"] == [], result["baseline"]
    assert result["undo"]["fields"] == [], result["undo"]
    for name in ("applied", "redo", "reopened"):
        fields = result[name]["fields"]
        assert len(fields) == 1, result[name]
        assert fields[0]["selectPage"] == "current", result[name]
        assert fields[0]["value"].isdigit(), result[name]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
