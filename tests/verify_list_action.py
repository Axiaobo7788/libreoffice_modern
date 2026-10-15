#!/usr/bin/env python3
"""Verify the controlled list-management ODT without trusting UI state."""

import sys
from zipfile import ZipFile
from xml.etree import ElementTree as ET


NS = {
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}
TEXT = f"{{{NS['text']}}}"


def joined(node):
    return "".join(node.itertext())


def containing_list(root, paragraph):
    parents = {child: parent for parent in root.iter() for child in parent}
    node = paragraph
    while node in parents:
        node = parents[node]
        if node.tag == TEXT + "list":
            return node
    return None


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: verify_list_action.py FILE restart|remove|continue")
    path, mode = sys.argv[1:]
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))

    paragraphs = {joined(p): p for p in root.findall(".//text:p", NS)}
    beta = paragraphs.get("Beta numbered item.")
    assert beta is not None, sorted(paragraphs)

    if mode == "baseline":
        alpha = paragraphs.get("Alpha numbered item.")
        assert alpha is not None
        alpha_list = containing_list(root, alpha)
        beta_list = containing_list(root, beta)
        assert alpha_list is not None and beta_list is alpha_list
        assert not any(item.get(TEXT + "start-value")
                       for item in alpha_list.findall("text:list-item", NS))
    elif mode == "restart":
        parent = containing_list(root, beta)
        assert parent is not None
        item = next(item for item in parent.findall("text:list-item", NS)
                    if beta in list(item.iter()))
        assert item.get(TEXT + "start-value") == "1", ET.tostring(item)
    elif mode == "remove":
        assert containing_list(root, beta) is None, ET.tostring(beta)
        alpha = paragraphs.get("Alpha numbered item.")
        assert alpha is not None and containing_list(root, alpha) is not None
    elif mode == "continue":
        beta_list = containing_list(root, beta)
        assert beta_list is not None
        assert (beta_list.get(TEXT + "continue-numbering") == "true" or
                beta_list.get(TEXT + "continue-list")), ET.tostring(beta_list)
    else:
        raise SystemExit(f"unsupported mode: {mode}")
    print(f"verified {mode} list structure: {path}")


if __name__ == "__main__":
    main()
