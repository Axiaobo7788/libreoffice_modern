#!/usr/bin/env python3
"""Verify a bounded Writer web-hyperlink insertion/save/history workflow."""
import argparse
import hashlib
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
XLINK = "http://www.w3.org/1999/xlink"


def flattened_text(node: ET.Element) -> str:
    return "".join(node.itertext())


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    links = [{"href": node.attrib.get(f"{{{XLINK}}}href", ""),
              "text": flattened_text(node)}
             for node in root.findall(f".//{{{TEXT}}}a")]
    return {"file": path.name,
            "contentSha256": hashlib.sha256(content).hexdigest(),
            "links": links}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("text")
    parser.add_argument("url")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    result = {phase: inspect(getattr(args, phase))
              for phase in ("baseline", "applied", "undo", "redo", "reopened")}
    expected = {"href": args.url, "text": args.text}
    assert expected not in result["baseline"]["links"], result["baseline"]
    assert expected not in result["undo"]["links"], result["undo"]
    for phase in ("applied", "redo", "reopened"):
        assert result[phase]["links"].count(expected) == 1, result[phase]
    assert result["baseline"]["links"] == result["undo"]["links"]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["links"] == result["redo"]["links"]
    assert result["applied"]["links"] == result["reopened"]["links"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
