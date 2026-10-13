#!/usr/bin/env python3
"""Independent saved-body/history oracle for owned literal Find workflows."""
import sys
from pathlib import Path
from zipfile import ZipFile
import xml.etree.ElementTree as ET

ns = {'o': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
      't': 'urn:oasis:names:tc:opendocument:xmlns:text:1.0'}
text = 'Alpha alpha 中文查找 Alpha omega 中文查找.'
files = list(map(Path, sys.argv[1:]))
if len(files) != 5:
    raise SystemExit('Expected baseline/search/undo/redo/reopen saved files')
contents = []
for path, expected in zip(files, [text, text, text, text + 'Z', text + 'Z']):
    with ZipFile(path) as archive:
        content = archive.read('content.xml')
    body = ET.fromstring(content).find('o:body/o:text', ns)
    paragraphs = [''.join(p.itertext()) for p in body.findall('t:p', ns)]
    if paragraphs != [expected]:
        raise SystemExit(f'{path.name}: saved Find/history body mismatch: {paragraphs!r}')
    contents.append(content)
if contents[0] != contents[1]:
    raise SystemExit('Find changed the saved content.xml, including its formatting')
print('PASS: literal Find preserves exact content.xml; edit Undo/Redo/reopen retain exact body')
