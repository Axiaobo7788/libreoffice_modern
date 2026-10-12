#!/usr/bin/env python3
"""Independent bounded ODT table/cell oracle; no native command success assumption."""
import hashlib,json,sys
from pathlib import Path
from xml.etree import ElementTree as E
from zipfile import ZipFile
NS={'office':'urn:oasis:names:tc:opendocument:xmlns:office:1.0','text':'urn:oasis:names:tc:opendocument:xmlns:text:1.0','table':'urn:oasis:names:tc:opendocument:xmlns:table:1.0','xlink':'http://www.w3.org/1999/xlink'}
def body(path):
 with ZipFile(path) as z:
  result=E.fromstring(z.read('content.xml')).find('office:body/office:text',NS)
  assert result is not None
  return result

def paragraphs(node):return [''.join(p.itertext()) for p in node.findall('text:p',NS)]
def links(node):return [(a.get('{'+NS['xlink']+'}href'),''.join(a.itertext())) for a in node.findall('.//text:a',NS)]
source,*saved=sys.argv[1:];assert len(saved) in (1,2,5,7)
shapes=[(0,0,False)] if len(saved)==1 else [(2,2,False),(2,2,True)] if len(saved)==2 else [(2,2,False),(0,0,False),(2,2,False),(2,2,True),(2,2,True),(1,1,False),(32,8,False)]
original=body(source);expected=paragraphs(original);assert not original.findall('.//table:table',NS)
shapes=shapes[:len(saved)]
checks=[]
for path,(rows,cols,filled) in zip(saved,shapes):
 node=body(path);tables=node.findall('.//table:table',NS)
 assert len(tables)==(1 if rows else 0),(path,len(tables))
 assert paragraphs(node)==expected+([''] if rows else []),(path,paragraphs(node),expected)
 assert links(node)==links(original),(path,links(node),links(original))
 values=[]
 for t in tables:
  assert t.get('{'+NS['table']+'}name')
  actualRows=t.findall('table:table-row',NS);assert len(actualRows)==rows,(path,len(actualRows),rows)
  for r in actualRows:
   cells=r.findall('table:table-cell',NS);assert len(cells)==cols,(path,len(cells),cols)
   values.append([''.join(c.itertext()) for c in cells])
 wanted=[['']*cols for _ in range(rows)]
 if filled:wanted[0]=['A1 中文','B1 value']
 assert values==wanted,(path,values,wanted)
 checks.append({'file':Path(path).name,'rows':rows,'columns':cols,'cells':rows*cols,'cellTextVerified':True,'originalParagraphsAndLinksPreserved':True,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
scope="Pre-dispatch rejection preserves original paragraphs/links with no table" if len(saved)==1 else "Controlled2x2/cell/Undo/Redo/ODT reopen"
if len(saved)==2:scope="Stale native cell-context replacement/insertion rejected; original A1/B1 and document preserved"
if len(saved)==7:scope+=" and1x1/32x8 dimension boundaries"
print(json.dumps({"status":"PASS","scope":scope+"; ODF oracle alone does not prove UI/nested/protection/arbitrary fidelity","checks":checks},ensure_ascii=False))
