#!/usr/bin/env python3
import argparse
import json
import sys
import zipfile
import xml.etree.ElementTree as ET


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("document")
    parser.add_argument("description")
    parser.add_argument("keywords_json")
    parser.add_argument("--title")
    parser.add_argument("--subject")
    args = parser.parse_args()

    expected_keywords = json.loads(args.keywords_json)
    if not isinstance(expected_keywords, list) or not all(
        isinstance(value, str) for value in expected_keywords
    ):
        raise ValueError("keywords_json must contain a string list")

    with zipfile.ZipFile(args.document) as package:
        root = ET.fromstring(package.read("meta.xml"))
    namespaces = {
        "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
        "dc": "http://purl.org/dc/elements/1.1/",
        "meta": "urn:oasis:names:tc:opendocument:xmlns:meta:1.0",
    }
    document_meta = root.find("office:meta", namespaces)
    if document_meta is None:
        raise ValueError("meta.xml has no office:meta element")
    description = document_meta.findtext("dc:description", default="",
                                         namespaces=namespaces)
    keywords = [
        element.text or ""
        for element in document_meta.findall("meta:keyword", namespaces)
    ]
    if description != args.description:
        raise AssertionError(
            f"description mismatch: {description!r} != {args.description!r}"
        )
    if keywords != expected_keywords:
        raise AssertionError(
            f"keywords mismatch: {keywords!r} != {expected_keywords!r}"
        )
    for name, expected in (("title", args.title), ("subject", args.subject)):
        if expected is None:
            continue
        actual = document_meta.findtext(f"dc:{name}", default="", namespaces=namespaces)
        if actual != expected:
            raise AssertionError(f"{name} mismatch: {actual!r} != {expected!r}")
    print(json.dumps({"description": description, "keywords": keywords},
                     ensure_ascii=False, sort_keys=True))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:  # Test oracle: preserve the exact failure.
        print(str(error), file=sys.stderr)
        raise SystemExit(1)
