#!/usr/bin/env python3
"""Verify bounded typed special-character insertion in a controlled ODT."""

import sys
from zipfile import ZipFile
from xml.etree import ElementTree as ET


NS = {
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
    "xlink": "http://www.w3.org/1999/xlink",
}


def joined(node):
    return "".join(node.itertext())


def main():
    if len(sys.argv) != 5:
        raise SystemExit(
            "usage: verify_special_character.py FILE EXPECTED SYMBOLS FONT"
        )
    path, expected, symbols, font = sys.argv[1:]
    with ZipFile(path) as archive:
        content = ET.fromstring(archive.read("content.xml"))
        roots = [content]
        if "styles.xml" in archive.namelist():
            roots.append(ET.fromstring(archive.read("styles.xml")))

    paragraphs = content.findall(".//text:p", NS)
    assert [joined(p) for p in paragraphs] == [expected, "Second PaRaGraph."], [
        joined(p) for p in paragraphs
    ]
    links = content.findall(".//text:a", NS)
    assert len(links) == 1
    assert links[0].get(f"{{{NS['xlink']}}}href") == \
        "https://example.invalid/case"
    assert joined(links[0]) == "LinkText"

    styles = {}
    for root in roots:
        for style in root.findall(".//style:style", NS):
            styles[style.get(f"{{{NS['style']}}}name")] = style

    matches = [span for span in content.findall(".//text:span", NS)
               if joined(span) == symbols]
    assert len(matches) == 1, [joined(span) for span in matches]
    style_name = matches[0].get(f"{{{NS['text']}}}style-name")
    style = styles.get(style_name)
    assert style is not None, style_name
    properties = style.find("style:text-properties", NS)
    assert properties is not None, style_name
    assert properties.get(f"{{{NS['fo']}}}font-family") == f"'{font}'", \
        properties.attrib
    assert properties.get(f"{{{NS['fo']}}}font-weight") == "bold", \
        properties.attrib
    print(f"verified special characters, font scope, hyperlink and text: {path}")


if __name__ == "__main__":
    main()
