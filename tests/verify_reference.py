#!/usr/bin/env python3
import hashlib
import sys
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

TEXT = "urn:oasis:names:tc:opendocument:xmlns:text:1.0"

def inspect(path: Path, target: str):
    with zipfile.ZipFile(path) as archive:
        content = archive.read("content.xml")
        root = ET.fromstring(content)
    refs = [node for node in root.iter(f"{{{TEXT}}}bookmark-ref")
            if node.get(f"{{{TEXT}}}ref-name") == target]
    return refs, hashlib.sha256(content).hexdigest()

target = sys.argv[1]
paths = [Path(value) for value in sys.argv[2:]]
assert len(paths) == 5, paths
phases = ["baseline", "applied", "undo", "redo", "reopened"]
counts = []
content_digests = []
for phase, path in zip(phases, paths):
    refs, content_digest = inspect(path, target)
    content_digests.append(content_digest)
    counts.append(len(refs))
    if phase in {"applied", "redo", "reopened"}:
        assert len(refs) == 1, (phase, len(refs))
        ref = refs[0]
        assert ref.get(f"{{{TEXT}}}reference-format") == "page", phase
        assert "".join(ref.itertext()).strip().isdigit(), (phase, list(ref.itertext()))
    else:
        assert not refs, (phase, len(refs))

assert content_digests[0] == content_digests[2], content_digests
assert content_digests[1] == content_digests[3] == content_digests[4], content_digests
digests = [hashlib.sha256(path.read_bytes()).hexdigest() for path in paths]
print({"target": target, "counts": counts,
       "contentSha256": content_digests, "packageSha256": digests})
