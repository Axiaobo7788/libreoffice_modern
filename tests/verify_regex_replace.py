#!/usr/bin/env python3
"""Verify bounded regular expression Replace and Replace All ODT snapshots."""

from __future__ import annotations

import hashlib
import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def fail(message: str) -> None:
    raise SystemExit(f"FAIL: {message}")


def paragraph_text(node: ElementTree.Element) -> str:
    text_s = f"{{{NS['text']}}}s"
    text_c = f"{{{NS['text']}}}c"
    text_tab = f"{{{NS['text']}}}tab"
    if node.tag == text_s:
        return " " * int(node.attrib.get(text_c, "1"))
    if node.tag == text_tab:
        return "\t"
    parts = [node.text] if node.text else []
    for child in node:
        parts.append(paragraph_text(child))
        if child.tail:
            parts.append(child.tail)
    return "".join(parts)


def read_paragraphs(path: Path) -> list[str]:
    if not path.is_file():
        fail(f"missing ODT: {path}")
    try:
        with zipfile.ZipFile(path) as archive:
            mimetype = archive.read("mimetype")
            content = archive.read("content.xml")
    except (OSError, KeyError, zipfile.BadZipFile) as error:
        fail(f"invalid ODT package {path}: {error}")
    if mimetype != b"application/vnd.oasis.opendocument.text":
        fail(f"unexpected ODT mimetype in {path}: {mimetype!r}")
    try:
        root = ElementTree.fromstring(content)
    except ElementTree.ParseError as error:
        fail(f"invalid content.xml in {path}: {error}")
    body = root.find("office:body/office:text", NS)
    if body is None:
        fail(f"missing office:body/office:text in {path}")
    return [paragraph_text(node) for node in body.findall(".//text:p", NS)]


def main() -> None:
    args = sys.argv[1:]
    if not args or len(args) % 3 != 0:
        fail("usage: verify_regex_replace.py --phase PATH EXPECTED_JSON [--phase ...]")
    checks = []
    for index in range(0, len(args), 3):
        flag, raw_path, raw_expected = args[index:index + 3]
        if flag != "--phase":
            fail(f"unexpected argument: {flag}")
        path = Path(raw_path)
        try:
            expected = json.loads(raw_expected)
        except json.JSONDecodeError as error:
            fail(f"invalid expected JSON: {error}")
        if not isinstance(expected, list) or not all(isinstance(x, str) for x in expected):
            fail("expected JSON must be a list of strings")
        actual = read_paragraphs(path)
        if actual != expected:
            fail(f"{path.name}: expected paragraphs {expected!r}, got {actual!r}")
        checks.append({
            "file": path.name,
            "paragraphs": actual,
            "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        })
    print(json.dumps({"status": "PASS", "checks": checks}, ensure_ascii=False))


if __name__ == "__main__":
    main()
