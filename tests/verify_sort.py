#!/usr/bin/env python3
"""Verify the bounded Writer Sort v1 save/undo/redo/reopen contract."""

from __future__ import annotations

import argparse
import json
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET


NS = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "table": "urn:oasis:names:tc:opendocument:xmlns:table:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}


def clean_text(element: ET.Element) -> str:
    return "".join(element.itertext()).strip()


def content_root(path: Path) -> ET.Element:
    with zipfile.ZipFile(path) as archive:
        return ET.fromstring(archive.read("content.xml"))


def paragraphs(path: Path) -> list[str]:
    root = content_root(path)
    body = root.find("office:body/office:text", NS)
    if body is None:
        raise ValueError(f"{path}: Writer body is missing")
    values: list[str] = []
    for child in body:
        if child.tag in {
            f"{{{NS['text']}}}p",
            f"{{{NS['text']}}}h",
        }:
            value = clean_text(child)
            if value:
                values.append(value)
    return values


def table_rows(path: Path) -> list[list[str]]:
    root = content_root(path)
    table = root.find(".//table:table", NS)
    if table is None:
        raise ValueError(f"{path}: table is missing")
    rows: list[list[str]] = []
    for row in table.findall("table:table-row", NS):
        values = [clean_text(cell) for cell in row.findall("table:table-cell", NS)]
        if values:
            rows.append(values)
    return rows


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--mode", choices=("text", "table"), required=True)
    parser.add_argument("--descending", action="store_true")
    parser.add_argument("baseline", type=Path)
    parser.add_argument("applied", type=Path)
    parser.add_argument("undone", type=Path)
    parser.add_argument("redone", type=Path)
    parser.add_argument("reopened", type=Path)
    args = parser.parse_args()

    expected_baseline = (
        ["Zulu", "Alpha", "Mike"]
        if args.mode == "text"
        else [["Zulu", "3"], ["Alpha", "1"], ["Mike", "2"]]
    )
    expected_sorted = sorted(
        expected_baseline,
        key=(lambda row: row if args.mode == "text" else row[0]),
        reverse=args.descending,
    )
    extract = paragraphs if args.mode == "text" else table_rows
    observed = {
        "baseline": extract(args.baseline),
        "applied": extract(args.applied),
        "undone": extract(args.undone),
        "redone": extract(args.redone),
        "reopened": extract(args.reopened),
    }
    expected = {
        "baseline": expected_baseline,
        "applied": expected_sorted,
        "undone": expected_baseline,
        "redone": expected_sorted,
        "reopened": expected_sorted,
    }
    if observed != expected:
        raise SystemExit(
            "Sort ODF mismatch:\n"
            + json.dumps(
                {"expected": expected, "observed": observed},
                ensure_ascii=False,
                indent=2,
            )
        )
    print(
        json.dumps(
            {
                "status": "VERIFIED",
                "mode": args.mode,
                "descending": args.descending,
                "observed": observed,
            },
            ensure_ascii=False,
            sort_keys=True,
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
