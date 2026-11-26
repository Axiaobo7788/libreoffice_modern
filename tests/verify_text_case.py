#!/usr/bin/env python3
"""Verify the controlled text-case ODT without trusting the UI state."""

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
    if len(sys.argv) not in (3, 4):
        raise SystemExit(
            "usage: verify_text_case.py FILE EXPECTED_FIRST_PARAGRAPH [EXPECTED_SECOND_PARAGRAPH]"
        )
    path = sys.argv[1]
    expected = sys.argv[2]
    expected_second = sys.argv[3] if len(sys.argv) == 4 else "Second PaRaGraph."
    with ZipFile(path) as archive:
        content = ET.fromstring(archive.read("content.xml"))
        roots = [content]
        if "styles.xml" in archive.namelist():
            roots.append(ET.fromstring(archive.read("styles.xml")))

    paragraphs = content.findall(".//text:p", NS)
    assert [joined(p) for p in paragraphs] == [expected, expected_second], [
        joined(p) for p in paragraphs
    ]
    links = content.findall(".//text:a", NS)
    assert len(links) == 1
    assert links[0].get(f"{{{NS['xlink']}}}href") == "https://example.invalid/case"

    styles = {}
    for root in roots:
        for style in root.findall(".//style:style", NS):
            styles[style.get(f"{{{NS['style']}}}name")] = style

    def property_for(text, attribute):
        candidates = [span for span in content.findall(".//text:span", NS)
                      if joined(span) == text]
        assert len(candidates) == 1, (text, [joined(span) for span in candidates])
        style_name = candidates[0].get(f"{{{NS['text']}}}style-name")
        style = styles.get(style_name)
        assert style is not None, style_name
        properties = style.find("style:text-properties", NS)
        assert properties is not None, style_name
        return properties.get(f"{{{NS['fo']}}}{attribute}")

    words = expected.split()
    assert property_for(words[0], "font-weight") == "bold"
    assert property_for(words[2], "font-style") == "italic"
    print(f"verified text case, hyperlink and formatting: {path}")


if __name__ == "__main__":
    main()
