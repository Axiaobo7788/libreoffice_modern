#!/usr/bin/env python3
"""Verify bounded Writer section insertion, rename, removal, and persistence."""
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
STYLE = "urn:oasis:names:tc:opendocument:xmlns:style:1.0"
XLINK = "http://www.w3.org/1999/xlink"


def inspect(path: Path) -> dict:
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
        styles = archive.read("styles.xml")
    root = ET.fromstring(content)
    styles_root = ET.fromstring(styles)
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

    # Removal is allowed to discard the section wrapper and its automatic
    # section style, but it must not rewrite the Writer content held by that
    # wrapper.  Keep a toolkit-independent semantic fingerprint of document
    # text, paragraph/text style references and definitions, and hyperlinks.
    # This deliberately excludes section-family styles because LibreOffice may
    # regenerate their implementation-only names after Undo.
    def local_name(tag: str) -> str:
        return tag.rsplit("}", 1)[-1]

    catalogue = {}
    for style_root in (root, styles_root):
        for node in style_root.iter(f"{{{STYLE}}}style"):
            family = node.attrib.get(f"{{{STYLE}}}family", "")
            name = node.attrib.get(f"{{{STYLE}}}name", "")
            if family not in ("paragraph", "text") or not name:
                continue
            properties = {}
            for child in node:
                for key, value in child.attrib.items():
                    properties[f"{local_name(child.tag)}.{local_name(key)}"] = value
            catalogue[(family, name)] = {
                "parent": node.attrib.get(f"{{{STYLE}}}parent-style-name", ""),
                "properties": properties,
            }

    def effective_properties(family: str, name: str,
                             seen: frozenset[str] = frozenset()) -> dict:
        if not name or name in seen or (family, name) not in catalogue:
            return {}
        entry = catalogue[(family, name)]
        result = effective_properties(family, entry["parent"],
                                      seen | frozenset((name,)))
        result.update(entry["properties"])
        return result

    def formatting_runs(paragraph: ET.Element) -> list[dict]:
        runs = []

        def append(text: str, properties: dict[str, str]) -> None:
            if not text:
                return
            fact = {"text": text, "properties": properties}
            if runs and runs[-1]["properties"] == properties:
                runs[-1]["text"] += text
            else:
                runs.append(fact)

        def walk(node: ET.Element, inherited: dict[str, str]) -> None:
            family = "paragraph" if node.tag in (
                f"{{{TEXT}}}p", f"{{{TEXT}}}h") else "text"
            local = dict(inherited)
            local.update({key: value for key, value in effective_properties(
                family, node.attrib.get(f"{{{TEXT}}}style-name", "")).items()
                if key.startswith("text-properties.")})
            append(node.text or "", local)
            for child in node:
                walk(child, local)
                append(child.tail or "", local)

        walk(paragraph, {})
        return runs

    paragraphs = []
    for node in root.iter():
        if node.tag in (f"{{{TEXT}}}p", f"{{{TEXT}}}h"):
            style_name = node.attrib.get(f"{{{TEXT}}}style-name", "")
            paragraphs.append({
                "kind": local_name(node.tag),
                "style": style_name,
                "properties": effective_properties("paragraph", style_name),
                "text": "".join(node.itertext()),
                "formattingRuns": formatting_runs(node),
            })
    links = [{
        "href": node.attrib.get(f"{{{XLINK}}}href", ""),
        "type": node.attrib.get(f"{{{XLINK}}}type", "simple"),
        "text": "".join(node.itertext()),
    } for node in root.iter(f"{{{TEXT}}}a")]

    return {
        "file": path.name,
        "contentSha256": hashlib.sha256(content).hexdigest(),
        "sections": [section["name"] for section in sections],
        "sectionDetails": sections,
        "semanticContent": {
            "paragraphs": paragraphs,
            "links": links,
        },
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


def assert_representative_formatting(document: dict) -> None:
    runs = [run for paragraph in document["semanticContent"]["paragraphs"]
            for run in paragraph["formattingRuns"]]
    required = {
        "text-properties.font-weight": "bold",
        "text-properties.font-style": "italic",
        "text-properties.text-underline-style": "solid",
        "text-properties.color": "#336699",
    }
    for key, value in required.items():
        assert any(run["properties"].get(key) == value for run in runs), {
            "missingFormatting": {key: value},
            "runs": runs,
        }
    # The fixture names the generic Sans face. LibreOffice resolves that name
    # to the installed Liberation Sans family when it rewrites the ODT. Both
    # are authoritative representations of the same explicit font run.
    assert any(
        "font" in run["text"] and (
            run["properties"].get("text-properties.font-name") == "Sans"
            or "Sans" in run["properties"].get(
                "text-properties.font-family", "")
        )
        for run in runs
    ), {"missingFormatting": "explicit Sans font run", "runs": runs}


def main() -> None:
    if len(sys.argv) > 1 and sys.argv[1] == "--removal-fixture":
        parser = argparse.ArgumentParser()
        parser.add_argument("--removal-fixture", action="store_true")
        parser.add_argument("source", type=Path)
        parser.add_argument("output", type=Path)
        parser.add_argument("name")
        args = parser.parse_args()

        def wrap_first_paragraph(content: bytes) -> bytes:
            assert b"<text:section" not in content, (
                "removal fixture source already contains a section")
            paragraph = re.search(rb"<text:p\b.*?</text:p>", content, re.S)
            assert paragraph, "removal fixture source has no paragraph"
            escaped = html.escape(args.name, quote=True).encode()
            formatting_paragraph = (
                b'<text:p>Preserve '
                b'<text:span text:style-name="LMRemoveBold">bold</text:span> '
                b'<text:span text:style-name="LMRemoveItalic">italic</text:span> '
                b'<text:span text:style-name="LMRemoveUnderline">underline</text:span> '
                b'<text:span text:style-name="LMRemoveColor">color</text:span> '
                b'<text:span text:style-name="LMRemoveFont">font</text:span>.'
                b'</text:p>')
            wrapped = (b'<text:section text:style-name="LMRemoveSection" '
                       b'text:name="' + escaped + b'">' +
                       paragraph.group(0) + formatting_paragraph +
                       b"</text:section>")
            styles = (
                b'<style:style style:name="LMRemoveSection" '
                b'style:family="section"><style:section-properties/>'
                b'</style:style>'
                b'<style:style style:name="LMRemoveBold" style:family="text">'
                b'<style:text-properties fo:font-weight="bold"/>'
                b'</style:style>'
                b'<style:style style:name="LMRemoveItalic" style:family="text">'
                b'<style:text-properties fo:font-style="italic"/>'
                b'</style:style>'
                b'<style:style style:name="LMRemoveUnderline" style:family="text">'
                b'<style:text-properties style:text-underline-style="solid" '
                b'style:text-underline-width="auto"/>'
                b'</style:style>'
                b'<style:style style:name="LMRemoveColor" style:family="text">'
                b'<style:text-properties fo:color="#336699"/>'
                b'</style:style>'
                b'<style:style style:name="LMRemoveFont" style:family="text">'
                b'<style:text-properties style:font-name="Sans"/>'
                b'</style:style>')
            assert b"</office:automatic-styles>" in content, (
                "removal fixture source has no automatic style container")
            content = (content[:paragraph.start()] + wrapped +
                       content[paragraph.end():])
            return content.replace(
                b"</office:automatic-styles>",
                styles + b"</office:automatic-styles>", 1)

        result = rewrite_content(args.source, args.output,
                                 wrap_first_paragraph)
        assert result["sections"] == [args.name], result
        assert_representative_formatting(result)
        print(json.dumps(result, ensure_ascii=False, sort_keys=True))
        return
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
    if len(sys.argv) > 1 and sys.argv[1] == "--remove":
        parser = argparse.ArgumentParser()
        parser.add_argument("--remove", action="store_true")
        parser.add_argument("name")
        parser.add_argument("baseline", type=Path)
        parser.add_argument("removed", type=Path)
        parser.add_argument("undo", type=Path)
        parser.add_argument("redo", type=Path)
        parser.add_argument("reopened", type=Path)
        args = parser.parse_args()
        result = {phase: inspect(getattr(args, phase))
                  for phase in ("baseline", "removed", "undo", "redo",
                                "reopened")}
        for phase in ("baseline", "undo"):
            assert result[phase]["sections"] == [args.name], result[phase]
        for phase in ("removed", "redo", "reopened"):
            assert result[phase]["sections"] == [], result[phase]
        baseline_content = result["baseline"]["semanticContent"]
        assert_representative_formatting(result["baseline"])
        for phase in ("removed", "undo", "redo", "reopened"):
            assert result[phase]["semanticContent"] == baseline_content, {
                "phase": phase,
                "expected": baseline_content,
                "actual": result[phase]["semanticContent"],
            }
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
