#!/usr/bin/env python3
"""Check the table-only geometry after apply, Undo and Redo."""

import sys
import zipfile
from xml.etree import ElementTree as ET

NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "table": "urn:oasis:names:tc:opendocument:xmlns:table:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def attr(node, prefix, name):
    return node.get(f"{{{NS[prefix]}}}{name}")


def table_layout(path):
    with zipfile.ZipFile(path) as odf:
        content = ET.fromstring(odf.read("content.xml"))
    table, = content.findall(".//office:text/table:table", NS)
    name = attr(table, "table", "name")
    style_name = attr(table, "table", "style-name")
    style, = [
        style for style in content.findall("./office:automatic-styles/style:style", NS)
        if attr(style, "style", "name") == style_name
    ]
    properties = style.find("style:table-properties", NS)
    row_sizes = [len(row.findall("table:table-cell", NS))
                 for row in table.findall("table:table-row", NS)]
    assert row_sizes == [2, 2], row_sizes
    text = tuple("".join(p.itertext())
                 for p in content.findall(".//office:text//text:p", NS))
    assert "Table geometry 中文" in text, text
    return name, attr(properties, "table", "align"), attr(properties, "style", "width"), text


def main():
    if len(sys.argv) != 5:
        raise SystemExit("usage: verify_table_layout.py BEFORE CENTERED UNDONE REDONE")
    before, after, undone, redone = map(table_layout, sys.argv[1:])
    assert before[1] == "margins", before
    assert after[1:3] == ("center", "4.5in"), after
    assert undone == before, (undone, before)
    assert redone == after, (redone, after)
    assert before[0] == after[0] and before[3] == after[3]


if __name__ == "__main__":
    main()
