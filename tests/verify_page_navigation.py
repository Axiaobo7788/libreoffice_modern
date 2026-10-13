#!/usr/bin/env python3
"""Saved ODF oracle for the real application physical page navigation workflow."""
from pathlib import Path
from zipfile import ZipFile
from xml.etree import ElementTree as E
import hashlib,json,sys,copy
base=Path(sys.argv[1]);ns={'o':'urn:oasis:names:tc:opendocument:xmlns:office:1.0','t':'urn:oasis:names:tc:opendocument:xmlns:text:1.0','s':'urn:oasis:names:tc:opendocument:xmlns:style:1.0','oo':'http://openoffice.org/2009/office'}
files=['baseline.odt','after-navigation.odt','undo-edit.odt','redo-edit.odt','reopened.odt']
contents={name:ZipFile(base/name).read('content.xml') for name in files}
roots={name:E.fromstring(data) for name,data in contents.items()}
bodies={name:root.find('o:body/o:text',ns) for name,root in roots.items()}
assert all(x is not None for x in bodies.values()), 'ODF body unavailable'
original=bodies['baseline.odt'];paragraphs=original.findall('t:p',ns);assert len(paragraphs)==152
assert ''.join(paragraphs[0].itertext())=='Architecture validation — page 1'
assert ''.join(paragraphs[-1].itertext())=='LibreOffice Modern real document tile rendering. Page 8, line 18. 中文输入验证。'
assert contents['baseline.odt']==contents['after-navigation.odt'], 'Native page navigation changed exact content.xml'
assert E.tostring(bodies['undo-edit.odt'])==E.tostring(original), 'Navigation interfered with edit Undo or body structure'
expected=copy.deepcopy(original);last=expected.findall('t:p',ns)[-1];assert len(last)==0, 'Unsupported oracle fixture body';span=E.SubElement(last,'{'+ns['t']+'}span',{'{'+ns['t']+'}style-name':'T1'});span.text='Z'
for name in ['redo-edit.odt','reopened.odt']:
 assert E.tostring(bodies[name])==E.tostring(expected), name+': edit history/body mismatch'
for name,root in roots.items():
 actual=root.find('o:automatic-styles',ns);reference=roots['baseline.odt'].find('o:automatic-styles',ns)
 if name in ['redo-edit.odt','reopened.odt']:
  assert len(actual)==len(reference)+1, name+': unexpected automatic styles'
  provenance=actual[-1];assert provenance.tag=='{'+ns['s']+'}style' and provenance.attrib=={'{'+ns['s']+'}name':'T1','{'+ns['s']+'}family':'text'}
  assert len(provenance)==1 and provenance[0].tag=='{'+ns['s']+'}text-properties' and list(provenance[0].attrib)==['{'+ns['oo']+'}rsid']
  import re
  assert re.fullmatch('[0-9a-fA-F]{8}',provenance[0].attrib['{'+ns['oo']+'}rsid']), 'Malformed edit rsid'
  actual=copy.deepcopy(actual);actual.remove(actual[-1])
 assert E.tostring(actual)==E.tostring(reference), name+': navigation/history changed paragraph formatting'
result={'status':'VERIFIED bounded saved ODF oracle','scope':'8 physical pages/152 paragraphs; navigation preserves exact content.xml; unsaved Z Undo/Redo/reopen preserve exact paragraph/body/format properties; only one native Z edit rsid span permitted','hashes':{name:hashlib.sha256((base/name).read_bytes()).hexdigest() for name in files},'contentXmlHashes':{name:hashlib.sha256(data).hexdigest() for name,data in contents.items()}}
(base/'odf-oracle.json').write_text(json.dumps(result,indent=2)+'\n');print(result['status'])
