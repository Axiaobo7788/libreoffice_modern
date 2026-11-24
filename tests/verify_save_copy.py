#!/usr/bin/env python3
"""Independent bounded ODF and OOXML oracle for Save a Copy."""

import json
import sys
from hashlib import sha256
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


COPY, SOURCE, READONLY, READONLY_COPY, WORD_COPY, READONLY_WORD = map(Path, sys.argv[1:])
NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    "style": "urn:oasis:names:tc:opendocument:xmlns:style:1.0",
    "fo": "urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0",
    "svg": "urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0",
}


def content(path: Path) -> bytes:
    with ZipFile(path) as archive:
        assert archive.testzip() is None, f"{path.name}: corrupt ODT member"
        return archive.read("content.xml")


def word_paragraphs(path: Path):
    word = {"w": "http://schemas.openxmlformats.org/wordprocessingml/2006/main"}
    with ZipFile(path) as archive:
        assert archive.testzip() is None, f"{path.name}: corrupt OOXML member"
        content_types = ET.fromstring(archive.read("[Content_Types].xml"))
        assert any(
            item.get("PartName") == "/word/document.xml"
            and item.get("ContentType")
            == "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"
            for item in content_types
        ), f"{path.name}: missing OOXML Word document content type"
        root = ET.fromstring(archive.read("word/document.xml"))
    body = root.find("w:body", word)
    assert body is not None, f"{path.name}: Word body unavailable"
    return [
        "".join(run.text or "" for run in paragraph.findall(".//w:t", word))
        for paragraph in body.findall("w:p", word)
    ]


def normalized_font_family(value):
    if value is None:
        return None
    return value.strip().strip("'\"")


def body_and_paragraphs(path: Path):
    root = ET.fromstring(content(path))
    body = root.find("office:body/office:text", NS)
    assert body is not None, f"{path.name}: Writer body unavailable"
    font_faces = {
        face.get(f"{{{NS['style']}}}name"): face.get(
            f"{{{NS['svg']}}}font-family"
        )
        for face in root.findall("office:font-face-decls/style:font-face", NS)
    }
    styles = {}
    for style in root.findall("office:automatic-styles/style:style", NS):
        properties = style.find("style:text-properties", NS)
        if properties is None:
            continue
        font_name = properties.get(f"{{{NS['style']}}}font-name")
        styles[style.get(f"{{{NS['style']}}}name")] = {
            "font-family": normalized_font_family(
                font_faces.get(font_name, font_name)
            ),
            "font-size": properties.get(f"{{{NS['fo']}}}font-size"),
            "font-weight": properties.get(f"{{{NS['fo']}}}font-weight"),
            "font-style": properties.get(f"{{{NS['fo']}}}font-style"),
            "color": properties.get(f"{{{NS['fo']}}}color"),
            "underline": properties.get(
                f"{{{NS['style']}}}text-underline-style"
            ),
        }
    paragraphs = [
        "".join(paragraph.itertext())
        for paragraph in body.findall(".//text:p", NS)
    ]
    formatting = [
        styles.get(paragraph.get(f"{{{NS['text']}}}style-name"), {})
        for paragraph in body.findall(".//text:p", NS)
    ]
    return ET.tostring(body), paragraphs, formatting


copy_body, copy_paragraphs, _ = body_and_paragraphs(COPY)
source_body, source_paragraphs, _ = body_and_paragraphs(SOURCE)
_, readonly_paragraphs, readonly_formatting = body_and_paragraphs(READONLY)
_, readonly_copy_paragraphs, readonly_copy_formatting = body_and_paragraphs(
    READONLY_COPY
)

assert copy_paragraphs == ["LM_SAVE_COPY_MARKER_7D31 中文"], copy_paragraphs
assert source_paragraphs == ["LM_SAVE_COPY_MARKER_7D31 中文 Later edit"], source_paragraphs
assert word_paragraphs(WORD_COPY) == copy_paragraphs
assert word_paragraphs(READONLY_WORD) == readonly_paragraphs
assert copy_body != source_body, "later ordinary Save unexpectedly rewrote the stored copy"
assert readonly_copy_paragraphs == readonly_paragraphs, (
    "readonly copy changed Writer paragraph content",
    readonly_copy_paragraphs,
    readonly_paragraphs,
)
assert readonly_copy_formatting == readonly_formatting, (
    "readonly copy changed Writer paragraph formatting",
    readonly_copy_formatting,
    readonly_formatting,
)

result = {
    "status": "VERIFIED bounded saved ODF and OOXML oracle",
    "scope": (
        "dirty Save a Copy snapshot, later ordinary source save, and readonly "
        "Writer body preservation"
    ),
    "sha256": {
        path.name: sha256(path.read_bytes()).hexdigest()
        for path in (COPY, SOURCE, READONLY, READONLY_COPY, WORD_COPY, READONLY_WORD)
    },
}
print(json.dumps(result, ensure_ascii=False, sort_keys=True))
