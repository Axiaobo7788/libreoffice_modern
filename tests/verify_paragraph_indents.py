#!/usr/bin/env python3
"""Verify saved direct indents and spacing on the controlled paragraph."""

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


def verify_proportional(document: str, percent: int) -> None:
    """Read automatic styles in the two controlled paragraphs independently."""
    with zipfile.ZipFile(document) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    styles = {
        node.get(f"{{{NS['style']}}}name"): node.find("style:paragraph-properties", NS)
        for node in root.findall("./office:automatic-styles/style:style", NS)
        if node.get(f"{{{NS['style']}}}family") == "paragraph"
    }
    facts = []
    for paragraph in root.findall(".//office:text/text:p", NS):
        style = styles.get(paragraph.get(f"{{{NS['text']}}}style-name"))
        height = style.get(f"{{{NS['fo']}}}line-height") if style is not None else None
        facts.append(("".join(paragraph.itertext()), height))
    assert facts == [
        ("Alpha formatting sample.", f"{percent}%"),
        ("Beta formatting sample.", None),
    ], facts


def verify_absolute(document: str, mode: int, hundredths: int) -> None:
    """Check native ODF distinguishes minimum and fixed height on Alpha only."""
    mode_keys = {
        5: f"{{{NS['style']}}}line-height-at-least",
        7: f"{{{NS['fo']}}}line-height",
    }
    assert mode in mode_keys and hundredths >= 0
    with zipfile.ZipFile(document) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    styles = {
        style.get(f"{{{NS['style']}}}name"): style.find("style:paragraph-properties", NS)
        for style in root.findall("./office:automatic-styles/style:style", NS)
        if style.get(f"{{{NS['style']}}}family") == "paragraph"
    }
    facts = []
    for paragraph in root.findall(".//office:text/text:p", NS):
        style = styles.get(paragraph.get(f"{{{NS['text']}}}style-name"))
        matching = {key: style.attrib[key] for key in mode_keys.values()
                    if style is not None and key in style.attrib}
        facts.append(("".join(paragraph.itertext()), matching))
    assert [text for text, _ in facts] == [
        "Alpha formatting sample.", "Beta formatting sample.",
    ], facts
    assert not facts[1][1], facts
    assert set(facts[0][1]) == {mode_keys[mode]}, facts
    assert math.isclose(inches(facts[0][1][mode_keys[mode]]),
                        hundredths / 100, abs_tol=0.0007), facts


def main() -> None:
    if len(sys.argv) == 5 and sys.argv[1] == "--absolute":
        verify_absolute(sys.argv[2], int(sys.argv[3]), int(sys.argv[4]))
        return
    if len(sys.argv) == 4 and sys.argv[1] == "--proportional":
        verify_proportional(sys.argv[2], int(sys.argv[3]))
        return
    if len(sys.argv) != 15:
        raise SystemExit(
            "usage: verify_paragraph_indents.py DOCUMENT LEFT ABOVE BELOW "
            "LINE_INDEX ALIGNMENT_INDEX HYPHENATE BREAK_ENABLED BREAK_TYPE "
            "BREAK_POSITION ALLOW_SPLIT KEEP_NEXT ORPHAN WIDOW")
    (document, left_text, above_text, below_text, line_index_text,
     alignment_index_text, hyphenate_text, break_enabled_text,
     break_type_text, break_position_text, allow_split_text, keep_next_text,
     orphan_text, widow_text) = sys.argv[1:]
    expected_left = float(left_text)
    expected_above = float(above_text)
    expected_below = float(below_text)
    line_index = int(line_index_text)
    alignment_index = int(alignment_index_text)
    hyphenate = hyphenate_text == "1"
    break_enabled = break_enabled_text == "1"
    break_type = int(break_type_text)
    break_position = int(break_position_text)
    if break_type not in (0, 1):
        raise AssertionError(f"invalid break type index {break_type}")
    if break_position not in (0, 1):
        raise AssertionError(f"invalid break position index {break_position}")
    allow_split = allow_split_text == "1"
    keep_next = keep_next_text == "1"
    orphan = orphan_text == "1"
    widow = widow_text == "1"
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
    text_properties = style.find("style:text-properties", NS)
    actual_left = inches(properties.get(f"{{{NS['fo']}}}margin-left", ""))
    actual_above = inches(properties.get(f"{{{NS['fo']}}}margin-top", ""))
    actual_below = inches(properties.get(f"{{{NS['fo']}}}margin-bottom", ""))
    if not math.isclose(actual_left, expected_left, abs_tol=0.006):
        raise AssertionError(
            f"saved left indent is {actual_left}in, expected {expected_left}in")
    if not math.isclose(actual_above, expected_above, abs_tol=0.006):
        raise AssertionError(
            f"saved top margin is {actual_above}in, expected {expected_above}in")
    if not math.isclose(actual_below, expected_below, abs_tol=0.006):
        raise AssertionError(
            f"saved bottom margin is {actual_below}in, expected {expected_below}in")
    expected_line_height = ("100%", "115%", "150%", "200%")[line_index]
    actual_line_height = properties.get(f"{{{NS['fo']}}}line-height", "")
    if actual_line_height != expected_line_height:
        raise AssertionError(
            f"saved line height is {actual_line_height!r}, "
            f"expected {expected_line_height!r}")
    expected_alignment = ("start", "end", "center", "justify")[alignment_index]
    actual_alignment = properties.get(f"{{{NS['fo']}}}text-align", "start")
    if actual_alignment != expected_alignment:
        raise AssertionError(
            f"saved alignment is {actual_alignment!r}, "
            f"expected {expected_alignment!r}")
    actual_hyphenate = (
        text_properties.get(f"{{{NS['fo']}}}hyphenate", "false")
        if text_properties is not None else "false"
    )
    expected_hyphenate = "true" if hyphenate else "false"
    if actual_hyphenate != expected_hyphenate:
        raise AssertionError(
            f"saved hyphenation is {actual_hyphenate!r}, "
            f"expected {expected_hyphenate!r}")
    expected_break_before = "auto"
    expected_break_after = "auto"
    if break_enabled:
        expected_break = ("page", "column")[break_type]
        if break_position == 0:
            expected_break_before = expected_break
        else:
            expected_break_after = expected_break
    actual_break_before = properties.get(
        f"{{{NS['fo']}}}break-before", "auto")
    actual_break_after = properties.get(
        f"{{{NS['fo']}}}break-after", "auto")
    if (actual_break_before, actual_break_after) != (
            expected_break_before, expected_break_after):
        raise AssertionError(
            "saved paragraph breaks are "
            f"before={actual_break_before!r} after={actual_break_after!r}, "
            f"expected before={expected_break_before!r} "
            f"after={expected_break_after!r}")
    expected_flow = {
        "keep-together": "auto" if allow_split else "always",
        "keep-with-next": "always" if keep_next else "auto",
        "orphans": "2" if orphan else "auto",
        "widows": "2" if widow else "auto",
    }
    actual_flow = {
        key: properties.get(f"{{{NS['fo']}}}{key}", "auto")
        for key in expected_flow
    }
    if actual_flow != expected_flow:
        raise AssertionError(
            f"saved text-flow properties are {actual_flow!r}, "
            f"expected {expected_flow!r}")
    print(
        "PASS: saved Alpha paragraph has "
        f"left={actual_left}in top={actual_above}in bottom={actual_below}in "
        f"line-height={actual_line_height} alignment={actual_alignment} "
        f"hyphenate={actual_hyphenate} "
        f"break-before={actual_break_before} break-after={actual_break_after} "
        f"text-flow={actual_flow}")


if __name__ == "__main__":
    main()
