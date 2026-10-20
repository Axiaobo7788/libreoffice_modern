#!/usr/bin/env python3
"""Verify the bounded Writer table-caption save/undo/redo lifecycle."""

from __future__ import annotations

import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
TABLE_NS = "urn:oasis:names:tc:opendocument:xmlns:table:1.0"
NS = {"text": TEXT_NS, "table": TABLE_NS}


def inspect(path: Path) -> dict[str, object]:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    sequences = [
        node
        for node in root.findall(".//text:sequence", NS)
        if node.get(f"{{{TEXT_NS}}}name") == "Table"
    ]
    paragraphs = [
        "".join(node.itertext())
        for node in root.findall(".//text:p", NS)
    ]
    return {
        "path": path.name,
        "sequence_count": len(sequences),
        "sequence_values": ["".join(node.itertext()) for node in sequences],
        "caption_paragraphs": [
            text for text in paragraphs if "Example caption 中文" in text
        ],
        "table_count": len(root.findall(".//table:table", NS)),
        "cell_count": len(root.findall(".//table:table-cell", NS)),
        "content_xml": content,
    }


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> int:
    if len(sys.argv) != 6:
        raise SystemExit(
            "usage: verify_table_caption.py BASELINE APPLIED UNDONE REDONE REOPENED"
        )
    phases = [inspect(Path(value)) for value in sys.argv[1:]]
    baseline, applied, undone, redone, reopened = phases
    for phase in phases:
        require(phase["table_count"] == baseline["table_count"],
                f"table count changed in {phase['path']}")
        require(phase["cell_count"] == baseline["cell_count"],
                f"table cell count changed in {phase['path']}")
    for phase in (baseline, undone):
        require(phase["sequence_count"] == 0,
                f"unexpected Table sequence in {phase['path']}")
        require(not phase["caption_paragraphs"],
                f"caption survived in {phase['path']}")
    for phase in (applied, redone, reopened):
        require(phase["sequence_count"] == 1,
                f"expected one Table sequence in {phase['path']}")
        require(phase["sequence_values"] == ["1"],
                f"unexpected Table sequence value in {phase['path']}")
        require(phase["caption_paragraphs"] == ["Table 1: Example caption 中文"],
                f"unexpected visible caption in {phase['path']}: "
                f"{phase['caption_paragraphs']}")
    require(applied["content_xml"] == redone["content_xml"],
            "redo did not restore the applied content.xml")
    require(redone["content_xml"] == reopened["content_xml"],
            "reopen changed the redone content.xml")
    report = {
        "caption": "Table 1: Example caption 中文",
        "phases": [
            {key: value for key, value in phase.items() if key != "content_xml"}
            for phase in phases
        ],
    }
    print(json.dumps(report, ensure_ascii=False, indent=2))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (AssertionError, ET.ParseError, KeyError, OSError, zipfile.BadZipFile) as exc:
        print(f"table-caption verification failed: {exc}", file=sys.stderr)
        raise SystemExit(1)
