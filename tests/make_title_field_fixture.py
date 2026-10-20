#!/usr/bin/env python3
"""Create a controlled ODT copy with a deterministic document title."""

import argparse
import tempfile
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

DC = "http://purl.org/dc/elements/1.1/"
MANIFEST = "urn:oasis:names:tc:opendocument:xmlns:manifest:1.0"
OFFICE = "urn:oasis:names:tc:opendocument:xmlns:office:1.0"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("title")
    args = parser.parse_args()
    if not args.title or any(ord(ch) < 0x20 and ch not in "\t" for ch in args.title):
        raise ValueError("title must be nonempty text without control characters")

    with zipfile.ZipFile(args.source) as source:
        try:
            meta = ET.fromstring(source.read("meta.xml"))
        except KeyError:
            meta = ET.Element(
                f"{{{OFFICE}}}document-meta",
                {f"{{{OFFICE}}}version": "1.3"},
            )
            ET.SubElement(meta, f"{{{OFFICE}}}meta")
        office_meta = meta.find(f"{{{OFFICE}}}meta")
        if office_meta is None:
            raise ValueError("meta.xml has no office:meta element")
        title = office_meta.find(f"{{{DC}}}title")
        if title is None:
            title = ET.SubElement(office_meta, f"{{{DC}}}title")
        title.text = args.title
        meta_bytes = ET.tostring(meta, encoding="utf-8", xml_declaration=True)
        package_manifest = ET.fromstring(source.read("META-INF/manifest.xml"))
        meta_entry = next(
            (
                entry
                for entry in package_manifest.findall(
                    f"{{{MANIFEST}}}file-entry"
                )
                if entry.attrib.get(f"{{{MANIFEST}}}full-path") == "meta.xml"
            ),
            None,
        )
        if meta_entry is None:
            ET.SubElement(
                package_manifest,
                f"{{{MANIFEST}}}file-entry",
                {
                    f"{{{MANIFEST}}}full-path": "meta.xml",
                    f"{{{MANIFEST}}}media-type": "text/xml",
                },
            )
        manifest_bytes = ET.tostring(
            package_manifest, encoding="utf-8", xml_declaration=True
        )

        args.target.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(
            prefix="title-field-", suffix=".odt", dir=args.target.parent,
            delete=False
        ) as temporary:
            temporary_path = Path(temporary.name)
        try:
            with zipfile.ZipFile(temporary_path, "w") as target:
                wrote_meta = False
                for info in source.infolist():
                    wrote_meta = wrote_meta or info.filename == "meta.xml"
                    target.writestr(
                        info,
                        manifest_bytes
                        if info.filename == "META-INF/manifest.xml"
                        else meta_bytes if info.filename == "meta.xml"
                        else source.read(info.filename),
                    )
                if not wrote_meta:
                    target.writestr("meta.xml", meta_bytes)
            temporary_path.replace(args.target)
        finally:
            temporary_path.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
