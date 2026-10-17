#!/usr/bin/env python3
"""Create an owned stale-TOC fixture from a Writer-generated ODT."""

import argparse
from pathlib import Path
from zipfile import ZIP_STORED, ZipFile


parser = argparse.ArgumentParser()
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()

with ZipFile(args.source) as archive:
    entries = [(info, archive.read(info.filename)) for info in archive.infolist()]

contents = dict((info.filename, data) for info, data in entries)
content = contents["content.xml"]
boundary = content.index(b"</text:table-of-content>")
before, body = content[:boundary], content[boundary:]
assert b"Chapter Gamma \xe4\xb8\xad\xe6\x96\x87" in before
assert body.count(b"Chapter Gamma \xe4\xb8\xad\xe6\x96\x87") == 1
body = body.replace(b"Chapter Gamma \xe4\xb8\xad\xe6\x96\x87",
                    b"Chapter Delta \xe4\xb8\xad\xe6\x96\x87", 1)
contents["content.xml"] = before + body

with ZipFile(args.output, "w") as output:
    for info, data in entries:
        output.writestr(info, contents[info.filename],
                        compress_type=(ZIP_STORED if info.filename == "mimetype"
                                       else info.compress_type))
