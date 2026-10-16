#!/usr/bin/env python3
"""Verify the bounded New Style by Example ODF semantics."""
import argparse
import xml.etree.ElementTree as ET
from zipfile import ZipFile

NS = {
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}
STYLE_NAME = f"{{{NS['style']}}}name"
STYLE_DISPLAY = f"{{{NS['style']}}}display-name"
STYLE_PARENT = f"{{{NS['style']}}}parent-style-name"
FONT_SIZE = f"{{{NS['fo']}}}font-size"
TEXT_STYLE = f"{{{NS['text']}}}style-name"
DISPLAY_NAME = "LM New Style \u4e2d\u6587"


def styles(root):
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
    parser.add_argument("mode", choices=("created", "undo", "redo"))
    parser.add_argument("document")
    args = parser.parse_args()
    with ZipFile(args.document) as archive:
        content = ET.fromstring(archive.read("content.xml"))
        named_root = ET.fromstring(archive.read("styles.xml"))
    named = styles(named_root)
    automatic = styles(content)
    paragraphs = content.findall(".//text:p", NS)
    assert ["".join(p.itertext()) for p in paragraphs] == [
        "Alpha formatting sample.",
        "Beta formatting sample.",
    ]
    created = next(
        (node for node in named.values()
         if node.get(STYLE_DISPLAY, node.get(STYLE_NAME)) == DISPLAY_NAME),
        None,
    )
    assert created is not None
    internal = created.get(STYLE_NAME)
    assert created.get(STYLE_PARENT) == "LMBodyA"
    assert font_size(created) == "18.5pt"
    assert paragraphs[1].get(TEXT_STYLE) == "LMBodyA"
    if args.mode in ("created", "redo"):
        assert paragraphs[0].get(TEXT_STYLE) == internal
    else:
        direct = paragraphs[0].get(TEXT_STYLE)
        assert direct != internal and direct in automatic
        assert automatic[direct].get(STYLE_PARENT) == "LMBodyA"
        assert font_size(automatic[direct]) == "18.5pt"


if __name__ == "__main__":
    main()
