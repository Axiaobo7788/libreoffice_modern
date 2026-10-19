"""Controlled EPUB package / subsequent ODT save oracle.

This proves serialization and editable-document identity for the bounded direct
export workflow. It is not an EPUB rendering or reader-compatibility claim.
"""

import json
import sys
from zipfile import ZIP_STORED, ZipFile
from xml.etree import ElementTree as E


arguments = sys.argv[1:]
assert len(arguments) >= 2, "usage: verify_epub_export.py EPUB ODT | EPUB --epub-only EXPECTED"
epub = arguments[0]
epub_only = arguments[1] == "--epub-only"
odt = None if epub_only else arguments[1]
expected_export = (arguments[2] if epub_only and len(arguments) == 3
                   else "EPUB export 中文 Second line")
with ZipFile(epub) as archive:
    assert archive.testzip() is None
    names = archive.namelist()
    assert names[0] == "mimetype", names
    info = archive.getinfo("mimetype")
    assert info.compress_type == ZIP_STORED
    assert archive.read("mimetype") == b"application/epub+zip"
    assert "META-INF/container.xml" in names
    assert "OEBPS/content.opf" in names
    opf = E.fromstring(archive.read("OEBPS/content.opf"))
    assert opf.attrib.get("version") == "3.0", opf.attrib
    sections = [name for name in names if name.startswith("OEBPS/sections/")
                and name.endswith(".xhtml")]
    assert sections, names
    exported_blocks = []
    for name in sections:
        section = E.fromstring(archive.read(name))
        for element in section.iter():
            local_name = element.tag.rsplit("}", 1)[-1]
            if local_name in {"p", "h1", "h2", "h3", "h4", "h5", "h6"}:
                text = " ".join("".join(element.itertext()).split())
                if text:
                    exported_blocks.append(text)
    exported_text = " ".join(exported_blocks)
    assert exported_text == expected_export, repr(exported_text)

ns = {
    "office": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
    "text": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
}
paragraphs = None
if odt is not None:
    with ZipFile(odt) as archive:
        assert archive.testzip() is None
        root = E.fromstring(archive.read("content.xml"))
        paragraphs = [
            "".join(paragraph.itertext())
            for paragraph in root.findall(".//office:body/office:text/text:p", ns)
        ]
        assert paragraphs == ["EPUB export 中文", "Second line"], paragraphs

print(json.dumps({
    "status": "PASS",
    "epubVersion": "3.0",
    "epubSnapshot": exported_text,
    "odtAfterExportSave": paragraphs,
}, ensure_ascii=False))
