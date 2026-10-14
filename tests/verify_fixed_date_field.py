#!/usr/bin/env python3
"""Verify the bounded Writer fixed-date field workflow."""
import hashlib
import json
import sys
import zipfile
from datetime import datetime
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    fields = []
    for field in root.findall(f".//{{{TEXT}}}date"):
        fields.append({
            "dateValue": field.attrib.get(f"{{{TEXT}}}date-value"),
            "fixed": field.attrib.get(f"{{{TEXT}}}fixed"),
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
            "usage: verify_fixed_date_field.py baseline applied undo redo reopened"
        )
    names = ("baseline", "applied", "undo", "redo", "reopened")
    result = {name: inspect(Path(path)) for name, path in zip(names, sys.argv[1:])}
    assert result["baseline"]["fields"] == [], result["baseline"]
    assert result["undo"]["fields"] == [], result["undo"]
    expected = None
    for name in ("applied", "redo", "reopened"):
        fields = result[name]["fields"]
        assert len(fields) == 1, result[name]
        field = fields[0]
        assert field["fixed"] == "true", result[name]
        assert field["dateValue"], result[name]
        datetime.fromisoformat(field["dateValue"])
        assert field["value"], result[name]
        identity = (field["dateValue"], field["value"])
        expected = expected or identity
        assert identity == expected, result[name]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
