#!/usr/bin/env python3
"""Check individually saved tab stops on two controlled Writer paragraphs."""

import sys
import zipfile
import xml.etree.ElementTree as ET

from verify_paragraph_indents import NS, inches


def main() -> None:
    document, *positions = sys.argv[1:]
    expected = [float(position) for position in positions]
    with zipfile.ZipFile(document) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    styles = {
        style.get(f"{{{NS['style']}}}name"): style
        for style in root.findall(".//office:automatic-styles/style:style", NS)
        if style.get(f"{{{NS['style']}}}family") == "paragraph"
    }
    paragraphs = root.findall(".//office:text/text:p", NS)
    assert ["".join(p.itertext()) for p in paragraphs] == [
        "Alpha formatting sample.", "Beta formatting sample."
    ]
    actual = []
    for paragraph in paragraphs:
        paragraph_style = styles.get(paragraph.get(f"{{{NS['text']}}}style-name"))
        stops = [] if paragraph_style is None else paragraph_style.findall(
            "style:paragraph-properties/style:tab-stops/style:tab-stop", NS)
        for stop in stops:
            assert stop.get(f"{{{NS['style']}}}type", "left") == "left"
            assert stop.get(f"{{{NS['style']}}}leader-style", "none") == "none"
        actual.append([inches(stop.attrib[f"{{{NS['style']}}}position"])
                       for stop in stops])
    assert actual == [expected, []], actual


if __name__ == "__main__":
    main()
