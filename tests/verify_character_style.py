#!/usr/bin/env python3
"""Verify that an ODF document stores the expected character style on text."""

import sys
import zipfile
import xml.etree.ElementTree as ET


NS = {
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: verify_character_style.py DOCUMENT EXPECTED_DISPLAY_NAME",
              file=sys.stderr)
        return 2
    path, expected = sys.argv[1:]
    try:
        with zipfile.ZipFile(path) as archive:
            content = ET.fromstring(archive.read("content.xml"))
            styles = ET.fromstring(archive.read("styles.xml"))
    except (OSError, KeyError, zipfile.BadZipFile, ET.ParseError) as error:
        print(f"cannot read ODF package: {error}", file=sys.stderr)
        return 1

    name_attr = f"{{{NS['style']}}}name"
    family_attr = f"{{{NS['style']}}}family"
    display_attr = f"{{{NS['style']}}}display-name"
    text_style_attr = f"{{{NS['text']}}}style-name"
    expected_names = {
        node.get(name_attr)
        for root in (styles, content)
        for node in root.findall(".//style:style", NS)
        if node.get(family_attr) == "text"
        and (node.get(display_attr) or node.get(name_attr)) == expected
        and node.get(name_attr)
    }
    references = [
        node.get(text_style_attr)
        for node in content.findall(".//text:span", NS)
        if node.get(text_style_attr) in expected_names and "".join(node.itertext())
    ]
    if not expected_names or not references:
        print(
            f"expected character style {expected!r} is not applied to document text",
            file=sys.stderr,
        )
        return 1
    print(
        f"verified character style {expected!r}: "
        f"{len(references)} styled text span(s)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
