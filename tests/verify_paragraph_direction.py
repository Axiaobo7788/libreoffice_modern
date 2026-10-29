#!/usr/bin/env python3
"""Verify bounded Writer paragraph-direction saves in controlled ODT files."""

import hashlib
import json
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    paragraphs = root.findall(".//text:p", NS)
    alpha = next(
        (node for node in paragraphs if "Alpha alignment sample" in "".join(node.itertext())),
        None,
    )
    if alpha is None:
        raise AssertionError("controlled Alpha paragraph is missing")
    style_name = alpha.get(f"{{{NS['text']}}}style-name")
    if not style_name:
        raise AssertionError("controlled Alpha paragraph has no direct style")
    style = next(
        (
            node
            for node in root.findall(".//office:automatic-styles/style:style", NS)
            if node.get(f"{{{NS['style']}}}name") == style_name
            and node.get(f"{{{NS['style']}}}family") == "paragraph"
        ),
        None,
    )
    if style is None:
        raise AssertionError(f"paragraph style {style_name!r} is missing")
    properties = style.find("style:paragraph-properties", NS)
    if properties is None:
        raise AssertionError("direct paragraph properties are missing")
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "paragraphText": ["".join(node.itertext()) for node in paragraphs],
        "writingMode": properties.get(f"{{{NS['style']}}}writing-mode"),
        "textAlign": properties.get(f"{{{NS['fo']}}}text-align"),
    }


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit(
            "usage: verify_paragraph_direction.py RTL_DOCUMENT LTR_DOCUMENT"
        )
    rtl = inspect(Path(sys.argv[1]))
    ltr = inspect(Path(sys.argv[2]))
    assert rtl["paragraphText"] == ltr["paragraphText"], (
        "paragraph-direction formatting changed controlled document text"
    )
    assert len(rtl["paragraphText"]) == 2, rtl["paragraphText"]
    assert rtl["writingMode"] == "rl-tb", rtl
    assert rtl["textAlign"] == "end", rtl
    assert ltr["writingMode"] == "lr-tb", ltr
    assert ltr["textAlign"] == "start", ltr
    assert rtl["contentSha256"] != ltr["contentSha256"], (
        "RTL and LTR saves unexpectedly have identical content"
    )
    print(json.dumps({"rtl": rtl, "ltr": ltr}, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
