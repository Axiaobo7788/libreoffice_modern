#!/usr/bin/env python3
"""Verify persisted bounded tracked-change decisions in controlled ODT files."""

import sys
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile


TEXT_NS = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"
OFFICE_NS = "urn:oasis:names:tc:opendocument:xmlns:office:1.0"


def body_live_text(root: ET.Element) -> str:
    parts = []
    tracked_tag = f"{{{TEXT_NS}}}tracked-changes"

    def walk(node: ET.Element) -> None:
        if node.tag == tracked_tag:
            if node.tail:
                parts.append(node.tail)
            return
        if node.text:
            parts.append(node.text)
        for child in node:
            walk(child)
        if node.tail:
            parts.append(node.tail)

    body = root.find(f".//{{{OFFICE_NS}}}text")
    if body is not None:
        walk(body)
    return "".join(parts)


def tracked_region_types(root: ET.Element) -> list[str]:
    types = []
    for region in root.findall(f".//{{{TEXT_NS}}}changed-region"):
        child_types = [
            child.tag.split("}", 1)[-1]
            for child in region
            if child.tag in {
                f"{{{TEXT_NS}}}insertion",
                f"{{{TEXT_NS}}}deletion",
                f"{{{TEXT_NS}}}format-change",
            }
        ]
        types.append("+".join(child_types))
    return types


def verify_reinstate_insert(path: Path) -> int:
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    regions = root.findall(f".//{{{TEXT_NS}}}changed-region")
    types = tracked_region_types(root)
    live = body_live_text(root)
    all_text = "".join(root.itertext())
    if "LM_REINSTATE_INSERT_8A1F" in live:
        raise SystemExit(
            f"reinstate-insert failed: marker still present in live body text: {live!r}"
        )
    if "LM_REINSTATE_INSERT_8A1F" not in all_text:
        raise SystemExit(
            "reinstate-insert failed: marker missing from tracked-changes archive"
        )
    if "LM_REINSTATE_FORMAT_2B7D" not in live or "Plain baseline paragraph." not in live:
        raise SystemExit("reinstate-insert failed: sibling body content missing")
    if len(regions) != 3 or types.count("deletion") < 1 or "format-change" not in types:
        raise SystemExit(
            f"reinstate-insert unexpected regions={len(regions)} types={types}"
        )
    print(f"VERIFIED reinstate-insert: regions={len(regions)} types={types}")
    return 0


def verify_reinstate_delete(path: Path) -> int:
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    regions = root.findall(f".//{{{TEXT_NS}}}changed-region")
    types = tracked_region_types(root)
    live = body_live_text(root)
    if "LM_REINSTATE_DELETE_4C9E" not in live:
        raise SystemExit(
            f"reinstate-delete failed: reinstated text missing from live body: {live!r}"
        )
    if "LM_REINSTATE_INSERT_8A1F" not in live or "LM_REINSTATE_FORMAT_2B7D" not in live:
        raise SystemExit("reinstate-delete failed: sibling body content missing")
    if len(regions) != 4 or types.count("insertion") < 2 or types.count("deletion") < 1:
        raise SystemExit(
            f"reinstate-delete unexpected regions={len(regions)} types={types}"
        )
    print(f"VERIFIED reinstate-delete: regions={len(regions)} types={types}")
    return 0


def body_paragraphs(root: ET.Element) -> list[str]:
    body = root.find(f".//{{{OFFICE_NS}}}text")
    if body is None:
        return []
    p_tag = f"{{{TEXT_NS}}}p"
    return [
        " ".join("".join(child.itertext()).split())
        for child in body
        if child.tag == p_tag
    ]


def region_snapshots(root: ET.Element) -> list[str]:
    return [
        " ".join("".join(region.itertext()).split())
        for region in root.findall(f".//{{{TEXT_NS}}}changed-region")
    ]


def verify_reinstate_undo(paths: list[Path]) -> int:
    if len(paths) != 5:
        raise SystemExit(
            "usage: verify_redline.py reinstate-undo "
            "BASELINE.odt APPLIED.odt UNDO.odt REDO.odt REOPENED.odt"
        )
    snapshots = []
    for path in paths:
        with ZipFile(path) as archive:
            root = ET.fromstring(archive.read("content.xml"))
        snapshots.append((
            body_paragraphs(root),
            tracked_region_types(root),
            region_snapshots(root),
        ))
    baseline, applied, undo, redo, reopened = snapshots
    if undo != baseline:
        raise SystemExit(f"reinstate-undo mismatch: undo={undo!r} != baseline={baseline!r}")
    if applied == baseline:
        raise SystemExit("reinstate-undo failed: applied equals baseline")
    if redo != applied or reopened != applied:
        raise SystemExit(
            f"reinstate-undo mismatch: applied={applied!r} redo={redo!r} reopened={reopened!r}"
        )
    print(f"VERIFIED reinstate-undo: baseline==undo ({baseline[1]}), applied==redo==reopened ({applied[1]})")
    return 0


def main() -> int:
    modes = {
        "accept", "reject", "bulk-accept", "bulk-reject",
        "next-accept-first", "next-reject-first",
        "next-accept-last", "next-reject-last",
        "reinstate-insert", "reinstate-delete", "reinstate-undo",
    }
    if len(sys.argv) < 3 or sys.argv[1] not in modes:
        raise SystemExit(
            "usage: verify_redline.py "
            "accept|reject|bulk-accept|bulk-reject|"
            "next-accept-first|next-reject-first|"
            "next-accept-last|next-reject-last|"
            "reinstate-insert|reinstate-delete|reinstate-undo DOCUMENT.odt [...]"
        )
    mode = sys.argv[1]
    if mode == "reinstate-insert":
        if len(sys.argv) != 3:
            raise SystemExit("usage: verify_redline.py reinstate-insert DOCUMENT.odt")
        return verify_reinstate_insert(Path(sys.argv[2]))
    if mode == "reinstate-delete":
        if len(sys.argv) != 3:
            raise SystemExit("usage: verify_redline.py reinstate-delete DOCUMENT.odt")
        return verify_reinstate_delete(Path(sys.argv[2]))
    if mode == "reinstate-undo":
        return verify_reinstate_undo([Path(p) for p in sys.argv[2:]])
    if len(sys.argv) != 3:
        raise SystemExit(
            "usage: verify_redline.py "
            "accept|reject|bulk-accept|bulk-reject|"
            "next-accept-first|next-reject-first|"
            "next-accept-last|next-reject-last DOCUMENT.odt"
        )
    path = Path(sys.argv[2])
    with ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    changed = root.findall(f".//{{{TEXT_NS}}}changed-region")
    starts = root.findall(f".//{{{TEXT_NS}}}change-start")
    ends = root.findall(f".//{{{TEXT_NS}}}change-end")
    next_mode = mode.startswith("next-")
    expected_markup = 1 if next_mode else 0
    if (len(changed), len(starts), len(ends)) != (expected_markup,) * 3:
        raise SystemExit(
            f"unexpected tracked markup: regions={len(changed)} "
            f"starts={len(starts)} ends={len(ends)} expected={expected_markup}"
        )
    text = "".join(root.itertext())
    if next_mode:
        markers = ["LM_BULK_REVISION_START_41D2", "LM_BULK_REVISION_END_A9C7"]
        present = [marker in text for marker in markers]
        expected = [True, True] if "-accept-" in mode else None
    else:
        markers = (
            ["LM_TRACKED_REVISION_7D3C"]
            if not mode.startswith("bulk-")
            else ["LM_BULK_REVISION_START_41D2", "LM_BULK_REVISION_END_A9C7"]
        )
        present = [marker in text for marker in markers]
        expected = [mode.endswith("accept")] * len(markers)
    valid = (present == expected if expected is not None
             else present.count(True) == 1 and present.count(False) == 1)
    if not valid:
        raise SystemExit(
            f"unexpected final text for {mode}: tracked markers present={present} "
            f"expected={expected}"
        )
    print(f"VERIFIED {mode}: no tracked markup; tracked markers present={present}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
