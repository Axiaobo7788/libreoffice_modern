#!/usr/bin/env python3
"""Verify the saved direct left indent on the controlled formatting fixture."""

import math
import sys
import zipfile
import xml.etree.ElementTree as ET


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}


def inches(value: str) -> float:
    if not value.endswith("in"):
        raise AssertionError(f"expected an inch value, got {value!r}")
    return float(value[:-2])


def main() -> None:
    if len(sys.argv) != 3:
        raise SystemExit("usage: verify_paragraph_indents.py DOCUMENT EXPECTED_INCHES")
    document, expected_text = sys.argv[1:]
    expected = float(expected_text)
    with zipfile.ZipFile(document) as archive:
        root = ET.fromstring(archive.read("content.xml"))

    paragraph = next(
        (node for node in root.findall(".//text:p", NS)
         if "Alpha" in "".join(node.itertext())),
        None,
    )
    if paragraph is None:
        raise AssertionError("controlled Alpha paragraph is missing")
    style_name = paragraph.get(f"{{{NS['text']}}}style-name")
    if not style_name:
        raise AssertionError("controlled Alpha paragraph has no direct style")
    style = next(
        (node for node in root.findall(".//office:automatic-styles/style:style", NS)
         if node.get(f"{{{NS['style']}}}name") == style_name and
         node.get(f"{{{NS['style']}}}family") == "paragraph"),
        None,
    )
    if style is None:
        raise AssertionError(f"paragraph style {style_name!r} is missing")
    properties = style.find("style:paragraph-properties", NS)
    if properties is None:
        raise AssertionError("direct paragraph properties are missing")
    actual = inches(properties.get(f"{{{NS['fo']}}}margin-left", ""))
    if not math.isclose(actual, expected, abs_tol=0.006):
        raise AssertionError(
            f"saved left indent is {actual}in, expected {expected}in")
    print(f"PASS: saved Alpha paragraph left indent is {actual}in")


if __name__ == "__main__":
    main()
