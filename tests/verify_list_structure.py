#!/usr/bin/env python3
"""Verify ODF <text:list>/<text:list-item>/<text:p> nesting and structure."""

import sys
from zipfile import ZipFile
from xml.etree import ElementTree as ET


NS = {
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}
TEXT = f"{{{NS['text']}}}"


def joined(node):
    return "".join(node.itertext())


def list_depth(parents, node):
    depth = 0
    cur = node
    while cur in parents:
        cur = parents[cur]
        if cur.tag == TEXT + "list":
            depth += 1
    return depth


def containing_list_item(parents, node):
    cur = node
    while cur in parents:
        cur = parents[cur]
        if cur.tag == TEXT + "list-item":
            return cur
    return None


def main():
    if len(sys.argv) != 3:
        raise SystemExit(
            "usage: verify_list_structure.py FILE "
            "baseline|demote_a|promote_a1|demote_sublevels|promote_sublevels|insert_unnumbered"
        )
    path, mode = sys.argv[1:]
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))

    parents = {child: parent for parent in root.iter() for child in parent}
    paragraphs = {joined(p): p for p in root.findall(".//text:p", NS)}

    def assert_depth(label, expected):
        node = paragraphs.get(label)
        assert node is not None, f"missing paragraph {label!r} in {sorted(paragraphs)}"
        actual = list_depth(parents, node)
        assert actual == expected, f"{label!r}: expected depth {expected}, got {actual}"
        return node

    if mode in ("baseline", "readonly_unchanged"):
        assert_depth("PLAIN_P1", 0)
        assert_depth("BULL_L0_A", 1)
        assert_depth("BULL_L1_A1", 2)
        assert_depth("BULL_L2_A1a", 3)
        assert_depth("BULL_L1_A2", 2)
        assert_depth("PLAIN_MID", 0)
        assert_depth("NUM_L0_1", 1)
        assert_depth("NUM_L1_1a", 2)
        assert_depth("NUM_L2_1ai", 3)
        assert_depth("DEEP_L8", 9)
        assert_depth("DEEP_L9", 10)
    elif mode == "demote_a":
        assert_depth("BULL_L0_A", 2)
        assert_depth("BULL_L1_A1", 2)
        assert_depth("BULL_L2_A1a", 3)
        assert_depth("BULL_L1_A2", 2)
        assert_depth("PLAIN_P1", 0)
    elif mode == "promote_a1":
        assert_depth("BULL_L0_A", 1)
        assert_depth("BULL_L1_A1", 1)
        assert_depth("BULL_L2_A1a", 3)
        assert_depth("BULL_L1_A2", 2)
    elif mode == "demote_sublevels":
        assert_depth("BULL_L0_A", 2)
        assert_depth("BULL_L1_A1", 3)
        assert_depth("BULL_L2_A1a", 4)
        assert_depth("BULL_L1_A2", 3)
        assert_depth("PLAIN_MID", 0)
    elif mode == "promote_sublevels":
        assert_depth("NUM_L0_1", 1)
        assert_depth("NUM_L1_1a", 1)
        assert_depth("NUM_L2_1ai", 2)
        assert_depth("PLAIN_MID", 0)
    elif mode == "insert_unnumbered":
        first = assert_depth("BULL_L1_A", 2)
        second = assert_depth("1", 2)
        item_first = containing_list_item(parents, first)
        item_second = containing_list_item(parents, second)
        list_parent = parents.get(item_first) if item_first is not None else None
        assert item_first is not None and item_first is item_second, (
            f"expected both paragraphs in the same <text:list-item>; "
            f"list_xml={ET.tostring(list_parent) if list_parent is not None else None}"
        )
        direct_paragraphs = [child for child in item_first if child.tag == TEXT + "p"]
        assert len(direct_paragraphs) >= 2 and direct_paragraphs[0] is first and direct_paragraphs[1] is second, (
            f"expected sequential unnumbered <text:p> inside list-item: {ET.tostring(item_first)}"
        )
    else:
        raise SystemExit(f"unsupported mode: {mode}")

    print(f"verified {mode} ODF list structure: {path}")


if __name__ == "__main__":
    main()
