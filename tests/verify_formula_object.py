#!/usr/bin/env python3
"""Verify the bounded Writer Formula Object package/history workflow."""
from pathlib import Path
from zipfile import ZipFile
import sys

FORMULA_MEDIA = "application/vnd.oasis.opendocument.formula"


def audit(path: str):
    with ZipFile(path) as package:
        names = set(package.namelist())
        manifest = package.read("META-INF/manifest.xml").decode("utf-8")
        content = package.read("content.xml").decode("utf-8")
        objects = sorted(
            name for name in names
            if name.startswith("Object ") and name.endswith("/content.xml")
        )
        nested = "\n".join(
            package.read(name).decode("utf-8") for name in objects
        )
        return {
            "objects": objects,
            "formula_media": FORMULA_MEDIA in manifest,
            "draw_object": "<draw:object" in content,
            "nested": nested,
        }


def require_formula(path: str, expected_source: str = ""):
    result = audit(path)
    assert len(result["objects"]) == 1, (path, result["objects"])
    assert result["formula_media"], path
    assert result["draw_object"], path
    assert "<math" in result["nested"], path
    if expected_source:
        assert expected_source in result["nested"], path
    return result


def require_absent(path: str):
    result = audit(path)
    assert not result["objects"], (path, result["objects"])
    assert not result["formula_media"], path
    assert not result["draw_object"], path


def main():
    if len(sys.argv) != 6:
        raise SystemExit(
            "usage: verify_formula_object.py inserted undone redone edited reopened"
        )
    inserted, undone, redone, edited, reopened = map(str, map(Path, sys.argv[1:]))
    require_formula(inserted)
    require_absent(undone)
    require_formula(redone)
    source = "{ E { ~ = ~ } m ~ c ^ 2 }"
    require_formula(edited, source)
    require_formula(reopened, source)
    print("formula object package/history workflow verified")


if __name__ == "__main__":
    main()
