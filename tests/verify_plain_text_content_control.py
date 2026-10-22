#!/usr/bin/env python3
import sys
import zipfile
import xml.etree.ElementTree as ET


LOEXT = "urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0"
TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path: str, expected_control: bool) -> None:
    with zipfile.ZipFile(path) as package:
        root = ET.fromstring(package.read("content.xml"))
    controls = root.findall(f".//{{{LOEXT}}}content-control")
    if expected_control:
        if len(controls) != 1:
            raise SystemExit(f"{path}: expected one content control, got {len(controls)}")
        control = controls[0]
        if control.get(f"{{{LOEXT}}}plain-text") != "true":
            raise SystemExit(f"{path}: content control is not plain-text")
        if "".join(control.itertext()) != "Alpha":
            raise SystemExit(f"{path}: selected text identity was not preserved")
    elif controls:
        raise SystemExit(f"{path}: Undo/baseline retained a content control")
    body = "".join(root.itertext())
    if "Alpha formatting sample." not in body:
        raise SystemExit(f"{path}: document text changed unexpectedly")
    if "Click here to enter text" in body:
        raise SystemExit(f"{path}: collapsed-cursor placeholder leaked into selection-only v1")


if len(sys.argv) != 6:
    raise SystemExit("usage: verify_plain_text_content_control.py baseline applied undo redo reopened")

inspect(sys.argv[1], False)
inspect(sys.argv[2], True)
inspect(sys.argv[3], False)
inspect(sys.argv[4], True)
inspect(sys.argv[5], True)
print("PASS: selection-only plain-text content control preserves text and exact Undo/Redo/save/reopen semantics")
