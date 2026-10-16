#!/usr/bin/env python3
"""Verify the controlled Update Style by Example ODF semantics."""
import argparse
import xml.etree.ElementTree as ET
from zipfile import ZipFile

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}
STYLE_NAME = f"{{{NS['style']}}}name"
STYLE_PARENT = f"{{{NS['style']}}}parent-style-name"
FONT_SIZE = f"{{{NS['fo']}}}font-size"
TEXT_STYLE = f"{{{NS['text']}}}style-name"


def style_map(root):
    return {
        node.get(STYLE_NAME): node
        for node in root.findall(".//style:style", NS)
        if node.get(STYLE_NAME)
    }


def font_size(node):
    props = node.find("style:text-properties", NS)
    return props.get(FONT_SIZE) if props is not None else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=("direct", "updated"))
    parser.add_argument("document")
    args = parser.parse_args()
    with ZipFile(args.document) as archive:
        content = ET.fromstring(archive.read("content.xml"))
        styles = ET.fromstring(archive.read("styles.xml"))
    named = style_map(styles)
    automatic = style_map(content)
    paragraphs = content.findall(".//text:p", NS)
    assert ["".join(p.itertext()) for p in paragraphs] == [
        "Alpha formatting sample.",
        "Beta formatting sample.",
    ]
    assert "LMBodyA" in named
    if args.mode == "updated":
        assert font_size(named["LMBodyA"]) == "18.5pt"
        assert [p.get(TEXT_STYLE) for p in paragraphs] == [
            "LMBodyA",
            "LMBodyA",
        ]
    else:
        assert font_size(named["LMBodyA"]) == "12pt"
        first_style = paragraphs[0].get(TEXT_STYLE)
        assert first_style != "LMBodyA" and first_style in automatic
        assert automatic[first_style].get(STYLE_PARENT) == "LMBodyA"
        assert font_size(automatic[first_style]) == "18.5pt"
        assert paragraphs[1].get(TEXT_STYLE) == "LMBodyA"


if __name__ == "__main__":
    main()
