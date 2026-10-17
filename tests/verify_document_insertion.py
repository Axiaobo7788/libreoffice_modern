#!/usr/bin/env python3
import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

MIME = b"application/vnd.oasis.opendocument.text"


def inspect(path: str) -> dict:
    p = Path(path)
    with p.open("rb") as stream:
        magic = stream.read(4)
    with zipfile.ZipFile(p) as archive:
        mime = archive.read("mimetype")
        root = ET.fromstring(archive.read("content.xml"))
    text = " ".join(value.strip() for value in root.itertext() if value.strip())
    return {"path": p.name, "magic": magic == b"PK\x03\x04",
            "mime": mime == MIME, "text": text}


def main() -> int:
    if len(sys.argv) != 7:
        raise SystemExit("expected blank, import, inserted, undo, redo and reopened ODTs")
    blank, imported, inserted, undo, redo, reopened = map(inspect, sys.argv[1:])
    # The target fixture deliberately contains the words "Alpha formatting
    # sample." across adjacent XML text nodes. Only the imported fixture's
    # Beta sentence is a unique content marker for this workflow.
    beta = "Beta formatting sample."
    assert beta not in blank["text"]
    assert beta in imported["text"]
    for result in (inserted, redo, reopened):
        assert result["magic"] and result["mime"]
        assert beta in result["text"]
    assert beta not in undo["text"]
    print(json.dumps({"blank": blank, "imported": imported,
                      "inserted": inserted, "undo": undo,
                      "redo": redo, "reopened": reopened},
                     ensure_ascii=False, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
