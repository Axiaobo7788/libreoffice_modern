#!/usr/bin/env python3
"""Verify bounded Writer named-section insertion/rename and persistence."""
import argparse
import hashlib
import html
import json
import re
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
XLINK = "http://www.w3.org/1999/xlink"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
    root = ET.fromstring(content)
    sections = []

    def walk(node: ET.Element, section_depth: int = 0) -> None:
        is_section = node.tag == f"{{{TEXT}}}section"
        depth = section_depth + int(is_section)
        if is_section:
            sources = [child.attrib.get(f"{{{XLINK}}}href", "")
                       for child in node.findall(f"{{{TEXT}}}section-source")]
            sections.append({
                "name": node.attrib.get(f"{{{TEXT}}}name", ""),
                "depth": depth,
                "protected": node.attrib.get(f"{{{TEXT}}}protected", "false"),
                "display": node.attrib.get(f"{{{TEXT}}}display", "true"),
                "condition": node.attrib.get(f"{{{TEXT}}}condition", ""),
                "sources": sources,
            })
        for child in node:
            walk(child, depth)

    walk(root)
    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "sections": [section["name"] for section in sections],
        "sectionDetails": sections,
    }


def rewrite_content(source_path: Path, output_path: Path, transform) -> dict:
    with zipfile.ZipFile(source_path) as source:
        members = [(info, source.read(info.filename))
                   for info in source.infolist()]
    content = next(data for info, data in members
                   if info.filename == "content.xml")
    content = transform(content)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=output_path.parent,
                                     delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        with zipfile.ZipFile(temporary_path, "w") as output:
            for info, data in members:
                output.writestr(info, content if info.filename == "content.xml"
                                else data)
        temporary_path.replace(output_path)
    finally:
        temporary_path.unlink(missing_ok=True)
    return inspect(output_path)


def main() -> None:
    if len(sys.argv) > 1 and sys.argv[1] == "--duplicate":
        parser = argparse.ArgumentParser()
        parser.add_argument("--duplicate", action="store_true")
        parser.add_argument("source", type=Path)
        parser.add_argument("output", type=Path)
        parser.add_argument("new_name")
        args = parser.parse_args()
        def duplicate_section(content: bytes) -> bytes:
            section = re.search(
                rb"<text:section\b.*?</text:section>", content, re.S)
            assert section, "source document has no section to duplicate"
            duplicate = re.sub(
                rb'text:name="[^"]*"',
                ('text:name="' + html.escape(args.new_name, quote=True) +
                 '"').encode(),
                section.group(0), count=1)
            return (content[:section.end()] + duplicate +
                    content[section.end():])

        result = rewrite_content(args.source, args.output, duplicate_section)
        assert result["sections"][-1] == args.new_name, result
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
    if len(sys.argv) > 1 and sys.argv[1] == "--variant":
        parser = argparse.ArgumentParser()
        parser.add_argument("--variant", action="store_true")
        parser.add_argument("mode", choices=("protected", "hidden",
                                               "conditional", "nested"))
        parser.add_argument("source", type=Path)
        parser.add_argument("output", type=Path)
        parser.add_argument("nested_name", nargs="?", default="Nested Section")
        args = parser.parse_args()

        def variant(content: bytes) -> bytes:
            start = re.search(rb"<text:section\b[^>]*>", content, re.S)
            assert start, "source document has no section"
            if args.mode == "protected":
                replacement = start.group(0)[:-1] + b' text:protected="true">'
            elif args.mode == "hidden":
                replacement = start.group(0)[:-1] + b' text:display="none">'
            elif args.mode == "conditional":
                replacement = (start.group(0)[:-1] +
                               b' text:display="condition"'
                               b' text:condition="ooow:1 == 1">')
            else:
                nested_name = html.escape(args.nested_name, quote=True).encode()
                replacement = (start.group(0) + b'<text:section text:name="' +
                               nested_name + b'"><text:p/></text:section>')
            return content[:start.start()] + replacement + content[start.end():]

        result = rewrite_content(args.source, args.output, variant)
        detail = result["sectionDetails"][0]
        if args.mode == "protected":
            assert detail["protected"] == "true", result
        elif args.mode == "hidden":
            assert detail["display"] == "none", result
        elif args.mode == "conditional":
            assert detail["display"] == "condition" and detail["condition"], result
        else:
            assert len(result["sections"]) == 2
            assert result["sectionDetails"][1]["depth"] == 2, result
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
    if len(sys.argv) > 1 and sys.argv[1] == "--expect-variant":
        parser = argparse.ArgumentParser()
        parser.add_argument("--expect-variant", action="store_true")
        parser.add_argument("mode", choices=("protected", "hidden",
                                               "conditional", "nested"))
        parser.add_argument("path", type=Path)
        parser.add_argument("name")
        parser.add_argument("nested_name", nargs="?", default="Nested Section")
        args = parser.parse_args()
        result = inspect(args.path)
        assert result["sections"][0] == args.name, result
        detail = result["sectionDetails"][0]
        if args.mode == "protected":
            assert detail["protected"] == "true", result
        elif args.mode == "hidden":
            assert detail["display"] == "none", result
        elif args.mode == "conditional":
            assert detail["display"] == "condition" and detail["condition"], result
        else:
            assert result["sections"] == [args.name, args.nested_name], result
            assert result["sectionDetails"][1]["depth"] == 2, result
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
    if len(sys.argv) > 1 and sys.argv[1] == "--expect":
        parser = argparse.ArgumentParser()
        parser.add_argument("--expect", action="store_true")
        parser.add_argument("path", type=Path)
        parser.add_argument("names", nargs="+")
        args = parser.parse_args()
        result = inspect(args.path)
        assert result["sections"] == args.names, result
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
    if len(sys.argv) > 1 and sys.argv[1] == "--rename":
        parser = argparse.ArgumentParser()
        parser.add_argument("--rename", action="store_true")
        parser.add_argument("old_name")
        parser.add_argument("new_name")
        parser.add_argument("baseline", type=Path)
        parser.add_argument("applied", type=Path)
        parser.add_argument("undo", type=Path)
        parser.add_argument("redo", type=Path)
        parser.add_argument("reopened", type=Path)
        args = parser.parse_args()
        result = {phase: inspect(getattr(args, phase))
                  for phase in ("baseline", "applied", "undo", "redo", "reopened")}
        for phase in ("baseline", "undo"):
            assert result[phase]["sections"] == [args.old_name], result[phase]
        for phase in ("applied", "redo", "reopened"):
            assert result[phase]["sections"] == [args.new_name], result[phase]
        assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
        assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
    parser = argparse.ArgumentParser()
    parser.add_argument("name")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undo", type=Path)
    parser.add_argument("redo", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()
    result = {phase: inspect(getattr(args, phase))
              for phase in ("baseline", "applied", "undo", "redo", "reopened")}
    assert result["baseline"]["sections"] == [], result["baseline"]
    assert result["undo"]["sections"] == [], result["undo"]
    for phase in ("applied", "redo", "reopened"):
        assert result[phase]["sections"] == [args.name], result[phase]
    assert result["baseline"]["contentSha256"] == result["undo"]["contentSha256"]
    assert result["applied"]["contentSha256"] == result["redo"]["contentSha256"]
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))


if __name__ == "__main__":
    main()
