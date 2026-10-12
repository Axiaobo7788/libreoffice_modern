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
args=sys.argv[1:]
dimensions=args[:1]==['--dimensions']
cellText=args[:1]==['--cell-text']
structure=args[:1]==['--structure']
if structure:
 mode=args[1];nonInitialCell=mode.endswith('-b2');operation=mode[:-3] if nonInitialCell else mode
 assert operation in ('rows-before','rows-after','columns-before','columns-after')
 source,*saved=args[2:];assert len(saved)==5
 changed=(3,2,True) if mode.startswith('rows') else (2,3,True)
 shapes=[(2,2,True),changed,(2,2,True),changed,changed]
elif cellText:
 expectedCells=args[1:3];assert len(expectedCells)==2
 source,*saved=args[3:];assert len(saved)==2
 shapes=[(2,2,True),(2,2,True)]
elif dimensions:
 rows,cols=map(int,args[1:3]);assert 1<=rows<=32 and 1<=cols<=32 and rows*cols<=256
 source,*saved=args[3:];assert len(saved)==1
 shapes=[(rows,cols,False)]
else:
 source,*saved=args;assert len(saved) in (1,2,5,7)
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
 if filled:
  if structure:
   if nonInitialCell:
    cells=[(0,0,'A1 中文'),(0,1,'B1 value'),(1,0,'A2 firstA2 second'),(1,1,'B2 value')]
    for r,c,text in cells:
     shiftedR=r+(1 if rows==3 and operation=='rows-before' and r==1 else 0)
     shiftedC=c+(1 if cols==3 and operation=='columns-before' and c==1 else 0)
     wanted[shiftedR][shiftedC]=text
    multiRow=2 if rows==3 and operation=='rows-before' else 1
    multiCell=actualRows[multiRow].findall('table:table-cell',NS)[0]
    assert paragraphs(multiCell)==['A2 first','A2 second'],(path,paragraphs(multiCell))
   else:
    ri=1 if operation=='rows-before' and rows==3 else 0
    ci=1 if operation=='columns-before' and cols==3 else 0
    wanted[ri][ci]='A1 中文'
    wanted[ri][ci+(2 if operation=='columns-after' and cols==3 else 1)]='B1 value'
  else:wanted[0]=expectedCells if cellText else ['A1 中文','B1 value']
 assert values==wanted,(path,values,wanted)
 checks.append({'file':Path(path).name,'rows':rows,'columns':cols,'cells':rows*cols,'cellTextVerified':True,'originalParagraphsAndLinksPreserved':True,'sha256':hashlib.sha256(Path(path).read_bytes()).hexdigest()})
scope="Explicit dimensions and empty cells" if dimensions else "Pre-dispatch rejection preserves original paragraphs/links with no table" if len(saved)==1 else "Controlled2x2/cell/Undo/Redo/ODT reopen"
if len(saved)==2:scope="Explicit native IME A1/B1 text and save/reopen" if cellText else "Stale native cell-context replacement/insertion rejected; original A1/B1 and document preserved"
if len(saved)==7:scope+=" and1x1/32x8 dimension boundaries"
if structure:scope="Argument-free "+mode+" native structure/cell preservation/Undo/Redo/save/reopen"
print(json.dumps({"status":"PASS","scope":scope+"; ODF oracle alone does not prove UI/nested/protection/arbitrary fidelity","checks":checks},ensure_ascii=False))
