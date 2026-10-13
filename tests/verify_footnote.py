#!/usr/bin/env python3
"""Verify the bounded Writer footnote workflow from saved ODF structure."""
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
    notes = root.findall(f".//{{{TEXT}}}note")
    details = []
    for note in notes:
        citation = note.find(f"{{{TEXT}}}note-citation")
        body = note.find(f"{{{TEXT}}}note-body")
        details.append({
            "class": note.attrib.get(f"{{{TEXT}}}note-class"),
            "citation": "" if citation is None else "".join(citation.itertext()),
            "body": "" if body is None else "".join(body.itertext()),
        })
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "notes": details,
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    result = {name: inspect(getattr(args, name))
              for name in ("baseline", "applied", "undo", "redo", "reopened")}
    expected = {"class": "footnote", "citation": "1", "body": "Footnote 中文."}
    assert result["baseline"]["notes"] == [], result["baseline"]
    assert result["undo"]["notes"] == [], result["undo"]
    for name in ("applied", "redo", "reopened"):
        assert result[name]["notes"] == [expected], result[name]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    # LibreOffice may legitimately reserialize package-local automatic style
    # identifiers after reopening. The note class/citation/body assertions
    # above are the stable ODF contract; byte identity is required only for
    # the same-session Undo and Redo pairs.
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
