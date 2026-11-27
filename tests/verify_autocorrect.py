#!/usr/bin/env python3
"""Verify controlled While Typing (OnlineAutoFormat) ODT persistence."""

from __future__ import annotations

import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def fail(message: str) -> None:
    raise SystemExit(f"FAIL: {message}")


def main() -> None:
    if len(sys.argv) != 5:
        fail(
            "usage: verify_autocorrect.py result.odt <on|off|both> "
            "expected-p1 expected-p2"
        )
    path = Path(sys.argv[1])
    mode = sys.argv[2]
    expected_p1 = sys.argv[3]
    expected_p2 = sys.argv[4]
    if mode not in {"on", "off", "both"}:
        fail(f"unsupported mode: {mode}")
    if not path.is_file():
        fail(f"missing ODT: {path}")
    try:
        with zipfile.ZipFile(path) as archive:
            content = archive.read("content.xml")
            mimetype = archive.read("mimetype")
    except (OSError, KeyError, zipfile.BadZipFile) as error:
        fail(f"invalid ODT package: {error}")
    if mimetype != b"application/vnd.oasis.opendocument.text":
        fail("unexpected ODT mimetype")
    try:
        root = ElementTree.fromstring(content)
    except ElementTree.ParseError as error:
        fail(f"invalid content.xml: {error}")
    paragraphs = [
        "".join(node.itertext())
        for node in root.iter(f"{{{TEXT_NS}}}p")
    ]
    if paragraphs != [expected_p1, expected_p2]:
        fail(f"unexpected paragraphs: {paragraphs!r}")
    p2 = paragraphs[1]
    if mode == "on":
        if "about " not in p2 or "abotu " in p2:
            fail(f"expected autocorrected 'about ' without 'abotu ', got {p2!r}")
    elif mode == "off":
        if "abotu " not in p2 or "about " in p2:
            fail(f"expected literal 'abotu ' without 'about ', got {p2!r}")
    elif mode == "both":
        if "about " not in p2 or "abotu " not in p2:
            fail(f"expected both 'about ' and 'abotu ', got {p2!r}")
        if p2.index("about ") > p2.index("abotu "):
            fail(f"expected 'about ' before 'abotu ', got {p2!r}")
    print(f"PASS: autocorrect ({mode}) verified in ODT")


if __name__ == "__main__":
    main()
