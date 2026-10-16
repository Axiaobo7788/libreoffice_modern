#!/usr/bin/env python3
"""Verify bounded paragraph-style deletion in saved ODF packages."""
import argparse
import xml.etree.ElementTree as ET
from zipfile import ZipFile

NS = {"style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0"}
STYLE_NAME = f"{{{NS['style']}}}name"
STYLE_DISPLAY = f"{{{NS['style']}}}display-name"


def paragraph_style_names(document):
    with ZipFile(document) as archive:
        root = ET.fromstring(archive.read("styles.xml"))
    return {
        node.get(STYLE_DISPLAY, node.get(STYLE_NAME))
        for node in root.findall(".//style:style", NS)
        if node.get(f"{{{NS['style']}}}family") == "paragraph"
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=("deleted", "undo", "redo", "reopened"))
    parser.add_argument("document")
    args = parser.parse_args()
    names = paragraph_style_names(args.document)
    assert "LMBodyA" in names
    if args.mode in ("deleted", "redo", "reopened"):
        assert "LMBodyB" not in names
    else:
        assert "LMBodyB" in names


if __name__ == "__main__":
    main()
