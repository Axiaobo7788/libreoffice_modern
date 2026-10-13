#!/usr/bin/env python3
"""Independent saved-document oracle for rejected multi-cell insertion."""
import sys
from xml.etree import ElementTree as ET
from zipfile import ZipFile

with ZipFile(sys.argv[1]) as before, ZipFile(sys.argv[2]) as after:
    original = before.read('content.xml')
    result = after.read('content.xml')
assert original == result, 'Rejected selection operation changed exact content.xml'
ns = {'o': 'urn:oasis:names:tc:opendocument:xmlns:office:1.0',
      't': 'urn:oasis:names:tc:opendocument:xmlns:table:1.0'}
body = ET.fromstring(result).find('o:body/o:text', ns)
assert body is not None
assert len(body.findall('.//t:table', ns)) == 1
assert len(body.findall('.//t:table-cell', ns)) == 4
assert 'A1 中文' in ''.join(body.itertext()) and 'B1 value' in ''.join(body.itertext())
print('VERIFIED: exact content.xml and both selected cells preserved')
