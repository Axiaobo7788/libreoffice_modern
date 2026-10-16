#!/usr/bin/env python3
import hashlib
import json
import sys
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
OFFICE = "urn:oasis:names:tc:opendocument:xmlns:office:1.0"
STYLE = "urn:oasis:names:tc:opendocument:xmlns:style:1.0"
FO = "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0"

expected = sys.argv[1]
paths = [Path(value) for value in sys.argv[2:]]
if len(paths) != 5:
    raise SystemExit("expected baseline, applied, undo, redo and reopened ODTs")


def content(path):
    with ZipFile(path) as package:
        raw = package.read("content.xml")
    return raw, ET.fromstring(raw)


raw = {}
roots = {}
for path in paths:
    raw[path.name], roots[path.name] = content(path)

baseline, applied, undo, redo, reopened = [path.name for path in paths]


def style_properties(root):
    result = {}
    for style in root.findall(f".//{{{STYLE}}}style"):
        name = style.get(f"{{{STYLE}}}name")
        if not name:
            continue
        properties = {}
        for child in style:
            if child.tag.endswith("-properties"):
                properties.update(child.attrib)
        result[name] = properties
    return result


def body_semantics(root, ignore_empty_spans=False):
    body = root.find(f"{{{OFFICE}}}body/{{{OFFICE}}}text")
    if body is None:
        raise SystemExit("document has no office:text body")
    styles = style_properties(root)
    paragraphs = []
    for paragraph in body.findall(f".//{{{TEXT}}}p"):
        spans = []
        for span in paragraph.findall(f".//{{{TEXT}}}span"):
            span_text = "".join(span.itertext())
            if ignore_empty_spans and not span_text:
                continue
            style_name = span.get(f"{{{TEXT}}}style-name", "")
            spans.append((span_text, style_name, styles.get(style_name, {})))
        links = []
        for link in paragraph.findall(f".//{{{TEXT}}}a"):
            links.append(("".join(link.itertext()), tuple(sorted(link.attrib.items()))))
        paragraph_style = paragraph.get(f"{{{TEXT}}}style-name", "")
        paragraphs.append({
            "text": "".join(paragraph.itertext()),
            "style": paragraph_style,
            "style_properties": styles.get(paragraph_style, {}),
            "spans": spans,
            "links": links,
        })
    return paragraphs


if body_semantics(roots[baseline]) != body_semantics(roots[undo]):
    raise SystemExit("Undo did not restore the baseline paragraph semantics")

expected_semantics = body_semantics(roots[applied], ignore_empty_spans=True)
if expected_semantics != body_semantics(roots[redo], ignore_empty_spans=True):
    raise SystemExit("Redo did not restore the pasted paragraph semantics")
if expected_semantics != body_semantics(roots[reopened], ignore_empty_spans=True):
    raise SystemExit("Reopen did not preserve the pasted paragraph semantics")

for name in (applied, redo, reopened):
    body = roots[name].find(f"{{{OFFICE}}}body/{{{OFFICE}}}text")
    if body is None or "".join(body.itertext()) != expected:
        raise SystemExit(f"{name}: pasted plain text mismatch")
    semantics = body_semantics(roots[name], ignore_empty_spans=True)
    if len(semantics) != 1 or semantics[0]["text"] != expected:
        raise SystemExit(f"{name}: paste did not produce one exact paragraph")
    if semantics[0]["links"]:
        raise SystemExit(f"{name}: unformatted paste retained a hyperlink")
    styled_nodes = [(semantics[0]["style"], semantics[0]["style_properties"])]
    styled_nodes.extend((style_name, properties)
                        for _, style_name, properties in semantics[0]["spans"])
    for style_name, properties in styled_nodes:
        if properties.get(f"{{{FO}}}font-weight") == "bold":
            raise SystemExit(
                f"{name}: pasted text retained bold formatting in {style_name}")

print(json.dumps({
    "status": "VERIFIED",
    "scope": "rich clipboard source pasted as exact plain text; semantic Undo/Redo/reopen preservation",
    "hashes": {name: hashlib.sha256(data).hexdigest() for name, data in raw.items()},
}, ensure_ascii=False))
