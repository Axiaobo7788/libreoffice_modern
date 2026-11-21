#!/usr/bin/env python3
"""Verify bounded literal Replace All snapshots in persisted ODT content."""

import hashlib
import json
import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

NS = {"office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
      "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0"}


def paragraphs(path):
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    body = root.find("office:body/office:text", NS)
    assert body is not None
    return ["".join(node.itertext()) for node in body.findall(".//text:p", NS)]


args = sys.argv[1:]
scoped = bool(args and args[0] == "--selection")
paths = [Path(value) for value in (args[1:] if scoped else args)]
if len(paths) != 5:
    raise SystemExit("usage: verify_literal_replace_all.py [--selection] baseline applied undo redo reopened")

if scoped:
    original = ["Scope target target", "Outside target target", "Scope target target"]
    replaced = ["Scope CHANGED CHANGED", "Outside target target", "Scope target target"]
else:
    original = ["Alpha alpha 中文查找 Alpha omega 中文查找."]
    replaced = ["Alpha alpha 已替换 Alpha omega 已替换."]
expected = [original, replaced, original, replaced, replaced]
checks = []
for path, wanted in zip(paths, expected):
    actual = paragraphs(path)
    assert actual == wanted, (path, actual, wanted)
    checks.append({"file": path.name,
                   "paragraphs": wanted,
                   "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})

print(json.dumps({"status": "PASS",
                  "scope": "Exact controlled ODT paragraphs for Replace All, Undo, Redo and reopen; no UI claim",
                  "checks": checks}, ensure_ascii=False))
