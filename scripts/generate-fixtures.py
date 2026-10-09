#!/usr/bin/env python3
"""Generate self-owned Writer fixtures; never inspect personal documents."""
import argparse
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
from html import escape
p = argparse.ArgumentParser(); p.add_argument('output', type=Path); args = p.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
paragraphs = []
for page in range(1, 9):
    paragraphs.append(f'<text:p text:style-name="PageStart">Architecture validation — page {page}</text:p>')
    for line in range(18):
        paragraphs.append(f'<text:p>LibreOffice Modern real document tile rendering. Page {page}, line {line+1}. 中文输入验证。</text:p>')
content = '''<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:style="urn:oasis:names:tc:opendocument:xmlns:style:1.0" xmlns:fo="urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0" office:version="1.3">
<office:automatic-styles><style:style style:name="PageStart" style:family="paragraph"><style:paragraph-properties fo:break-before="page"/></style:style></office:automatic-styles><office:body><office:text>''' + ''.join(paragraphs) + '</office:text></office:body></office:document-content>'
manifest = '''<?xml version="1.0"?><manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0" manifest:version="1.3"><manifest:file-entry manifest:full-path="/" manifest:media-type="application/vnd.oasis.opendocument.text"/><manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/></manifest:manifest>'''
with ZipFile(args.output/'多页 validation.odt', 'w', ZIP_DEFLATED) as z:
    z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)
    z.writestr('content.xml', content); z.writestr('META-INF/manifest.xml', manifest)
