#!/usr/bin/env python3
import sys
import zipfile
import xml.etree.ElementTree as ET

OFFICE = "urn:oasis:names:tc:opendocument:xmlns:office:1.0"
DC = "http://purl.org/dc/elements/1.1/"
TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"


def inspect(path):
    with zipfile.ZipFile(path) as archive:
        root = ET.fromstring(archive.read("content.xml"))
    annotations = root.findall(f".//{{{OFFICE}}}annotation")
    ends = root.findall(f".//{{{OFFICE}}}annotation-end")
    return [
        (
            "".join(node.itertext()),
            "".join(node.find(f"{{{DC}}}creator").itertext())
            if node.find(f"{{{DC}}}creator") is not None else "",
        )
        for node in annotations
    ], len(ends)


def main():
    if len(sys.argv) != 9:
        raise SystemExit(
            "usage: verify_comment.py selected|collapsed text author "
            "baseline applied undo redo reopened")
    mode, text, author = sys.argv[1:4]
    phases = dict(zip(("baseline", "applied", "undo", "redo", "reopened"),
                      sys.argv[4:]))
    for phase, path in phases.items():
        comments, ends = inspect(path)
        present = phase in ("applied", "redo", "reopened")
        if not present:
            assert comments == [], (phase, comments)
            assert ends == 0, (phase, ends)
            continue
        assert len(comments) == 1, (phase, comments)
        body, creator = comments[0]
        assert text in body, (phase, body)
        assert creator == author, (phase, creator)
        assert ends == (1 if mode == "selected" else 0), (phase, ends)
    print(f"comment oracle PASS ({mode})")


if __name__ == "__main__":
    main()
