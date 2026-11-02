#!/usr/bin/env python3
"""Verify the saved ODF result of the bounded Character workflow."""

import argparse
import xml.etree.ElementTree as ET
from zipfile import ZipFile


NS = {
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def text_style_properties(path):
    with ZipFile(path) as package:
        root = ET.fromstring(package.read("content.xml"))

    styles = {}
    for node in root.findall(".//style:style", NS):
        if node.get("{%s}family" % NS["style"]) != "text":
            continue
        name = node.get("{%s}name" % NS["style"])
        properties = node.find("style:text-properties", NS)
        if name and properties is not None:
            styles[name] = properties

    result = []
    for span in root.findall(".//text:span", NS):
        text = "".join(span.itertext()).strip()
        style_name = span.get("{%s}style-name" % NS["text"])
        properties = styles.get(style_name)
        if text and properties is not None:
            family = properties.get("{%s}font-family" % NS["fo"], "")
            entry = {
                "text": text,
                "family": family.strip("'\""),
                "style": properties.get(
                    "{%s}font-style-name" % NS["style"], ""),
                "size": properties.get("{%s}font-size" % NS["fo"], ""),
                "weight": properties.get("{%s}font-weight" % NS["fo"], ""),
                "outline": properties.get(
                    "{%s}text-outline" % NS["style"], ""),
                "line_through_style": properties.get(
                    "{%s}text-line-through-style" % NS["style"], ""),
                "line_through_type": properties.get(
                    "{%s}text-line-through-type" % NS["style"], ""),
                "position": properties.get(
                    "{%s}text-position" % NS["style"], ""),
                "rotation_angle": properties.get(
                    "{%s}text-rotation-angle" % NS["style"], ""),
                "rotation_scale": properties.get(
                    "{%s}text-rotation-scale" % NS["style"], ""),
                "letter_kerning": properties.get(
                    "{%s}letter-kerning" % NS["style"], ""),
                "hyphenate": properties.get(
                    "{%s}hyphenate" % NS["fo"], ""),
                "text_combine": properties.get(
                    "{%s}text-combine" % NS["style"], ""),
                "text_combine_start": properties.get(
                    "{%s}text-combine-start-char" % NS["style"], ""),
                "text_combine_end": properties.get(
                    "{%s}text-combine-end-char" % NS["style"], ""),
            }
            # The controlled fixture also contains a language-only automatic
            # span whose text starts with "Alpha". It is not a Character Font
            # result and must not be mistaken for a conflicting font run.
            if any(entry[key] for key in (
                    "family", "style", "size", "weight", "outline",
                    "line_through_style", "line_through_type", "position",
                    "rotation_angle", "rotation_scale", "letter_kerning",
                    "hyphenate", "text_combine", "text_combine_start",
                    "text_combine_end")):
                result.append(entry)
    return result


parser = argparse.ArgumentParser()
parser.add_argument("document")
args = parser.parse_args()

expected = {
    "text": "Alpha",
    "family": "Liberation Mono",
    "style": "Bold",
    "size": "14pt",
    "weight": "bold",
    "outline": "true",
    "line_through_style": "solid",
    "line_through_type": "single",
    "position": "super 58%",
    "rotation_angle": "90",
    "rotation_scale": "line-height",
    "letter_kerning": "true",
    "hyphenate": "false",
    "text_combine": "lines",
    "text_combine_start": "(",
    "text_combine_end": ")",
}
matches = [entry for entry in text_style_properties(args.document)
           if entry["text"] == expected["text"]]
if matches != [expected]:
    raise SystemExit(
        f"expected one saved Character Font span {expected!r}, got {matches!r}")
print(f"character-format: verified {args.document}")
