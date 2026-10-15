#!/usr/bin/env python3
"""Verify saved font colors in repository-owned Writer fixtures."""
import argparse
import xml.etree.ElementTree as ET
from zipfile import ZipFile

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}


def paragraph_colors(path):
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    styles = {}
    for style in root.findall(".//style:style", NS):
        name = style.get("{%s}name" % NS["style"])
        props = style.find("style:text-properties", NS)
        if name and props is not None:
            styles[name] = props.get("{%s}color" % NS["fo"])
    result = []
    for paragraph in root.findall(".//text:p", NS):
        text = "".join(paragraph.itertext()).strip()
        if text:
            result.append((text, styles.get(
                paragraph.get("{%s}style-name" % NS["text"]))))
    return result


parser = argparse.ArgumentParser()
parser.add_argument("phase", choices=("baseline", "green"))
parser.add_argument("document")
args = parser.parse_args()
actual = paragraph_colors(args.document)
expected = ([
    ("Red controlled paragraph.", "#ff0000"),
    ("Blue controlled paragraph.", "#0000ff"),
] if args.phase == "baseline" else [
    ("Red controlled paragraph.", "#008000"),
    ("Blue controlled paragraph.", "#008000"),
])
if actual != expected:
    raise SystemExit(f"{args.phase}: expected {expected!r}, got {actual!r}")
print(f"font-color-{args.phase}: verified {args.document}")
