#!/usr/bin/env python3
import sys
import zipfile
from xml.etree import ElementTree as ET


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
}


def attribute(prefix, name):
    return f"{{{NS[prefix]}}}{name}"


def main() -> int:
    if len(sys.argv) != 4:
        print("usage: verify_language_selection.py ODT language country", file=sys.stderr)
        return 2
    with zipfile.ZipFile(sys.argv[1]) as archive:
        document = ET.fromstring(archive.read("content.xml"))
    language, country = sys.argv[2:]
    styles = set()
    for style in document.findall("./office:automatic-styles/style:style", NS):
        props = style.find("./style:text-properties", NS)
        if (props is not None
                and props.get(attribute("fo", "language")) == language
                and props.get(attribute("fo", "country")) == country):
            styles.add(style.get(attribute("style", "name")))
    paragraphs = document.findall("./office:body/office:text/text:p", NS)
    contents = ["".join(p.itertext()) for p in paragraphs]
    formatted = [
        (index, "".join(node.itertext()))
        for index, paragraph in enumerate(paragraphs)
        for node in paragraph.iter()
        if node.get(attribute("text", "style-name")) in styles
    ]
    if contents != ["MiXeD 中文 LinkText SUF", "UNSELECTED SECOND 中文"] or formatted != [(0, "MiXeD")]:
        print(f"expected only the selected text to be {language}-{country}: "
              f"paragraphs={contents!r}, matching spans={formatted!r}", file=sys.stderr)
        return 1
    print(f"verified persisted language identity {language}-{country} on the selected text only")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
